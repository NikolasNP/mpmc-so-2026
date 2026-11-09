#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "../include/common.h"
#include "../include/consumidor.h"
#include "../include/consumo.h"
#include "../include/msg_mod.h"

/*
 * Interface esperada do modulo de memoria compartilhada (integrante 2).
 * Declarada como weak enquanto shm_mod.c nao existe: se a funcao nao for
 * linkada, o ponteiro vale NULL e o consumidor informa que o paradigma 1
 * ainda nao esta disponivel, em vez de quebrar a compilacao do projeto.
 *
 *   bloqueante = 1: espera ate haver mensagem
 *   bloqueante = 0: se vazio, retorna -1 com errno = EAGAIN (ou ENOMSG)
 *
 * Quando shm_mod.h for publicado, trocar esta declaracao pelo #include.
 */
extern int shm_receive(int estrutura, mensagem_t *m, int bloqueante)
    __attribute__((weak));

/* Le uma mensagem da estrutura idx. Retorna 0, ou -1 com errno.
 * Estrutura vazia em modo nao bloqueante => errno = ENOMSG. */
static int receber(int paradigma, int idx, mensagem_t *m, int bloqueante) {
    int r;

    for (;;) {
        if (paradigma == PARADIGMA_MSG) {
            r = msg_receive(idx, m, bloqueante ? MSG_BLOQUEANTE : MSG_NAO_BLOQUEANTE);
        } else if (paradigma == PARADIGMA_SHM) {
            if (shm_receive == NULL) { errno = ENOSYS; return -1; }
            r = shm_receive(idx, m, bloqueante);
        } else {
            errno = EINVAL;
            return -1;
        }

        if (r == 0) return 0;
        if (errno == EINTR) continue;           /* sinal: tenta de novo */
        if (errno == EAGAIN) errno = ENOMSG;    /* uniformiza "vazio" */
        return -1;
    }
}

static double atraso(const struct timespec *envio) {
    struct timespec agora;
    clock_gettime(CLOCK_REALTIME, &agora);
    return (agora.tv_sec - envio->tv_sec) + (agora.tv_nsec - envio->tv_nsec) / 1e9;
}

int consumidor_executar(int paradigma, int idx, int n_msgs, int ack) {
    pid_t eu = getpid();
    int bloqueante = (ack == 1);
    int consumidas = 0;
    mensagem_t m;

    if (n_msgs < 1 || n_msgs > MAX_MSGS || (ack != 1 && ack != 2)) {
        fprintf(stderr, "[consumidor %d] erro: parametros invalidos\n", (int)eu);
        return -1;
    }

    while (consumidas < n_msgs) {
        if (receber(paradigma, idx, &m, bloqueante) < 0) {
            if (errno == ENOMSG && !bloqueante) {
                printf("[consumidor %d] erro: estrutura %d sem mensagens suficientes; "
                       "consumidas %d de %d\n", (int)eu, idx, consumidas, n_msgs);
                fflush(stdout);
                return consumidas;
            }
            if (errno == ENOSYS)
                fprintf(stderr, "[consumidor %d] erro: paradigma %d ainda nao implementado\n",
                        (int)eu, paradigma);
            else if (errno == ENOENT)
                fprintf(stderr, "[consumidor %d] erro: estrutura %d nao existe\n", (int)eu, idx);
            else
                fprintf(stderr, "[consumidor %d] erro ao receber da estrutura %d: %s\n",
                        (int)eu, idx, strerror(errno));
            fprintf(stderr, "[consumidor %d] consumidas %d de %d\n", (int)eu, consumidas, n_msgs);
            return -1;
        }

        consumidas++;
        if (consumo_registrar(idx) < 0)
            fprintf(stderr, "[consumidor %d] aviso: falha ao contabilizar: %s\n",
                    (int)eu, strerror(errno));
        /* produtor pode ja ter terminado (ack=2): erro ignorado de proposito */
        consumo_confirmar(m.pid);

        printf("[consumidor %d] estrutura %d: msg %d do produtor %d (atraso %.3f s)\n",
               (int)eu, idx, m.seq, (int)m.pid, atraso(&m.envio));
        fflush(stdout);
    }

    printf("[consumidor %d] terminou: %d mensagem(ns) consumida(s) da estrutura %d\n",
           (int)eu, consumidas, idx);
    fflush(stdout);
    return consumidas;
}
