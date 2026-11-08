#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <sys/types.h>

#include "../include/common.h"
#include "../include/produtor.h"

/* Assinaturas esperadas dos modulos IPC (a combinar com integrantes 2 e 3) */
extern int shm_enviar(int idx, mensagem_t *msg, int aguarda_ack);
extern int msg_enviar(int idx, mensagem_t *msg, int aguarda_ack);
extern int shm_get_total(void);
extern int msg_get_total(void);

static int envia_mensagem(int paradigma, int destino, int seq_local, int ack) {
    mensagem_t msg;
    
    msg.pid = getpid();
    msg.seq = seq_local;
    clock_gettime(CLOCK_REALTIME, &msg.envio);

    int aguarda = (ack == 1);

    if (paradigma == PARADIGMA_SHM) {
        return shm_enviar(destino, &msg, aguarda);
    } else if (paradigma == PARADIGMA_MSG) {
        return msg_enviar(destino, &msg, aguarda);
    }
    
    return -1;
}

int produtor_executar(int paradigma, int p_idx, int n_msgs, int ack) {
    pid_t pid = getpid();

    if (n_msgs < 1 || n_msgs > MAX_MSGS) {
        fprintf(stderr, "[Produtor %d] Erro: limite eh de 1 a %d mensagens.\n", pid, MAX_MSGS);
        return -1;
    }

    /* Caso p > 0: envio direcionado a um produtor/estrutura especifica */
    if (p_idx > 0) {
        for (int i = 1; i <= n_msgs; i++) {
            if (envia_mensagem(paradigma, p_idx, i, ack) < 0) {
                fprintf(stderr, "[Produtor %d] Falha no envio da msg %d.\n", pid, i);
                return -1;
            }
        }
    } 
    /* Caso p == 0: padrao striped distribuindo ciclicamente entre 1 e total_estruturas */
    else if (p_idx == 0) {
        int total = (paradigma == PARADIGMA_SHM) ? shm_get_total() : msg_get_total();
        
        if (total <= 0) {
            fprintf(stderr, "[Produtor %d] Erro: Quantidade de estruturas IPC invalida.\n", pid);
            return -1;
        }

        for (int i = 1; i <= n_msgs; i++) {
            int destino = ((i - 1) % total) + 1;
            if (envia_mensagem(paradigma, destino, i, ack) < 0) {
                fprintf(stderr, "[Produtor %d] Falha no envio striped da msg %d para o destino %d.\n", pid, i, destino);
                return -1;
            }
        }
    }

    return 0;
}