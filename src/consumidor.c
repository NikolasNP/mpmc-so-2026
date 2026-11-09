#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "../include/common.h"
#include "../include/consumidor.h"
#include "../include/consumo.h"
#include "../include/msg_mod.h"
#include "../include/shm_mod.h"

/* Le uma mensagem da estrutura idx. Retorna 0, ou -1 com errno.
 * Estrutura vazia em modo nao bloqueante => errno = ENOMSG. */
static int receber(int paradigma, int idx, mensagem_t *m, int bloqueante) {
    int r;

    for (;;) {
        if (paradigma == PARADIGMA_MSG) {
            r = msg_receive(idx, m, bloqueante ? MSG_BLOQUEANTE : MSG_NAO_BLOQUEANTE);
        } else if (paradigma == PARADIGMA_SHM) {
            shm_modo_t modo = bloqueante
                ? SHM_BLOQUEANTE
                : SHM_NAO_BLOQUEANTE;

            r = shm_receive(idx, m, modo);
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

/* Consome ate n_msgs da estrutura idx (ja com a vez). Retorna quantas
 * consumiu; em erro de comunicacao retorna -1 e deixa o motivo em errno. */
static int consumir(int paradigma, int idx, int n_msgs, int bloqueante, int *consumidas) {
    mensagem_t m;

    while (*consumidas < n_msgs) {
        if (receber(paradigma, idx, &m, bloqueante) < 0) return -1;

        (*consumidas)++;
        if (consumo_registrar(idx) < 0)
            fprintf(stderr, "[consumidor %d] aviso: falha ao contabilizar: %s\n",
                    (int)getpid(), strerror(errno));
        /* produtor pode ja ter terminado (ack=2): erro ignorado de proposito */
        consumo_confirmar(m.pid);
    }
    return 0;
}

int consumidor_executar(int paradigma, int idx, int n_msgs, int ack) {
    pid_t eu = getpid();
    int bloqueante = (ack == 1);
    int consumidas = 0;
    int r, erro;

    if (n_msgs < 1 || n_msgs > MAX_MSGS || (ack != 1 && ack != 2)) {
        fprintf(stderr, "[consumidor %d] erro: parametros invalidos\n", (int)eu);
        return -1;
    }

    /* um consumidor por vez em cada estrutura (atendidos em ordem de chegada) */
    if (consumo_entrar(idx, bloqueante) < 0) {
        if (errno == EAGAIN) {
            printf("[consumidor %d] erro: estrutura %d ocupada por outro consumidor; "
                   "consumidas 0 de %d\n", (int)eu, idx, n_msgs);
            fflush(stdout);
            return 0;
        }
        if (errno == ENOENT)
            fprintf(stderr, "[consumidor %d] erro: estrutura %d nao existe\n", (int)eu, idx);
        else
            fprintf(stderr, "[consumidor %d] erro: %s\n", (int)eu, strerror(errno));
        return -1;
    }

    r = consumir(paradigma, idx, n_msgs, bloqueante, &consumidas);
    erro = errno;
    consumo_sair(idx);

    if (r < 0) {
        if (erro == ENOMSG && !bloqueante) {
            printf("[consumidor %d] erro: estrutura %d sem mensagens suficientes; "
                   "consumidas %d de %d\n", (int)eu, idx, consumidas, n_msgs);
            fflush(stdout);
            return consumidas;
        }
        fprintf(stderr, "[consumidor %d] erro ao receber da estrutura %d: %s; "
                "consumidas %d de %d\n", (int)eu, idx, strerror(erro), consumidas, n_msgs);
        return -1;
    }

    printf("[consumidor %d] terminou: %d mensagem(ns) consumida(s) da estrutura %d\n",
           (int)eu, consumidas, idx);
    fflush(stdout);
    return consumidas;
}
