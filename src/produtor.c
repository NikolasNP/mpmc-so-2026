#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <sys/types.h>

#include "../include/common.h"
#include "../include/produtor.h"
#include "../include/msg_mod.h"
#include "../include/shm_mod.h"

static int envia_mensagem(int paradigma, int destino, int seq_local, int ack) {
    mensagem_t msg;
    
    // Preenche os dados da mensagem conforme common.h
    msg.pid = getpid();
    msg.seq = seq_local;
    clock_gettime(CLOCK_REALTIME, &msg.envio);

    if (paradigma == PARADIGMA_SHM) {
        // Converte o ack numerico (1=Espera, 2=Nao Espera) para o tipo shm_modo_t
        shm_modo_t modo = (ack == 1) ? SHM_BLOQUEANTE : SHM_NAO_BLOQUEANTE;
        return shm_send(destino, &msg, modo);
    } 
    else if (paradigma == PARADIGMA_MSG) {
        // Converte o ack numerico para o tipo msg_modo_t
        msg_modo_t modo = (ack == 1) ? MSG_BLOQUEANTE : MSG_NAO_BLOQUEANTE;
        return msg_send(destino, &msg, modo);
    }
    
    return -1;
}

int produtor_executar(int P, int paradigma, int p_idx, int n_msgs, int ack) {
    pid_t pid = getpid();

    if (n_msgs < 1 || n_msgs > MAX_MSGS) {
        fprintf(stderr, "[Produtor %d] Erro: limite eh de 1 a %d mensagens.\n", pid, MAX_MSGS);
        return -1;
    }

    /* Caso p > 0: envio direcionado a um produtor/estrutura especifica */
    if (p_idx > 0) {
        for (int i = 1; i <= n_msgs; i++) {
            if (envia_mensagem(paradigma, p_idx, i, ack) < 0) {
                fprintf(stderr, "[Produtor %d] Falha no envio da msg %d para destino %d.\n", pid, i, p_idx);
                return -1;
            }
        }
    } 
    /* Caso p == 0: padrao striped distribuindo ciclicamente entre 1 e P */
    else if (p_idx == 0) {
        if (P <= 0) {
            fprintf(stderr, "[Produtor %d] Erro: Quantidade de estruturas IPC invalida.\n", pid);
            return -1;
        }

        for (int i = 1; i <= n_msgs; i++) {
            // Distribuicao de 1 ate P usando o resto da divisao
            int destino = ((i - 1) % P) + 1;
            
            if (envia_mensagem(paradigma, destino, i, ack) < 0) {
                fprintf(stderr, "[Produtor %d] Falha no envio striped da msg %d para destino %d.\n", pid, i, destino);
                return -1;
            }
        }
    }

    return 0;
}