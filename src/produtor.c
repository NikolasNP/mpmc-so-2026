#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <sys/types.h>

#include "../include/common.h"
#include "../include/produtor.h"
#include "../include/msg_mod.h"
#include "../include/consumo.h"

/* Interface esperada do modulo shm (integrante 2); weak ate shm_mod.c existir */
extern int shm_send(int estrutura, const mensagem_t *m, int bloqueante)
    __attribute__((weak));

static int envia_mensagem(int paradigma, int destino, int seq_local) {
    mensagem_t msg;
    
    msg.pid = getpid();
    msg.seq = seq_local;
    clock_gettime(CLOCK_REALTIME, &msg.envio);

    /* o envio sempre bloqueia se o buffer estiver cheio; o ack so decide
     * se o produtor espera a confirmacao de consumo no final */
    if (paradigma == PARADIGMA_SHM) {
        return shm_send ? shm_send(destino, &msg, 1) : -1;
    } else if (paradigma == PARADIGMA_MSG) {
        return msg_send(destino, &msg, MSG_BLOQUEANTE);
    }
    
    return -1;
}

int produtor_executar(int paradigma, int p_idx, int n_msgs, int ack) {
    pid_t pid = getpid();

    if (n_msgs < 1 || n_msgs > MAX_MSGS) {
        fprintf(stderr, "[Produtor %d] Erro: limite eh de 1 a %d mensagens.\n", pid, MAX_MSGS);
        return -1;
    }

    /* bloqueia o sinal de confirmacao antes de enviar a primeira mensagem */
    consumo_preparar_confirmacao();

    /* Caso p > 0: envio direcionado a um produtor/estrutura especifica */
    if (p_idx > 0) {
        for (int i = 1; i <= n_msgs; i++) {
            if (envia_mensagem(paradigma, p_idx, i) < 0) {
                fprintf(stderr, "[Produtor %d] Falha no envio da msg %d.\n", pid, i);
                return -1;
            }
        }
    } 
    /* Caso p == 0: padrao striped distribuindo ciclicamente entre 1 e total_estruturas */
    else if (p_idx == 0) {
        int total = consumo_estruturas();
        
        if (total <= 0) {
            fprintf(stderr, "[Produtor %d] Erro: Quantidade de estruturas IPC invalida.\n", pid);
            return -1;
        }

        for (int i = 1; i <= n_msgs; i++) {
            int destino = ((i - 1) % total) + 1;
            if (envia_mensagem(paradigma, destino, i) < 0) {
                fprintf(stderr, "[Produtor %d] Falha no envio striped da msg %d para o destino %d.\n", pid, i, destino);
                return -1;
            }
        }
    }

    /* ack=1: espera a confirmacao de que todas as mensagens foram consumidas */
    if (ack == 1) {
        printf("[Produtor %d] %d mensagem(ns) enviada(s); aguardando consumo\n", pid, n_msgs);
        fflush(stdout);
        if (consumo_aguardar_confirmacoes(n_msgs) < 0) return -1;
        printf("[Produtor %d] todas as %d mensagens foram consumidas\n", pid, n_msgs);
        fflush(stdout);
    }

    return 0;
}