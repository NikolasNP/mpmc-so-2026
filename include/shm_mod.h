#ifndef SHM_MOD_H
#define SHM_MOD_H

#include "common.h"


typedef enum {
    SHM_BLOQUEANTE,
    SHM_NAO_BLOQUEANTE
} shm_modo_t;

int shm_init(int quantidade_produtores);

int shm_send(int produtor, const mensagem_t *mensagem, shm_modo_t modo);

int shm_receive(int produtor, mensagem_t *mensagem, shm_modo_t modo);

int shm_destroy(void);

int shm_get_total(void);

long shm_total_consumido(int produtor);

int shm_consumidor_entrar(int produtor, shm_modo_t modo);
int shm_consumidor_sair(int produtor);

#endif
