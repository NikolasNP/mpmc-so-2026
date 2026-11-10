#ifndef MSG_MOD_H
#define MSG_MOD_H

#include "common.h"


typedef enum {
    MSG_BLOQUEANTE,
    MSG_NAO_BLOQUEANTE
} msg_modo_t;







int msg_init(int quantidade_produtores);




int msg_send(int produtor, const mensagem_t *mensagem, msg_modo_t modo);




int msg_receive(int produtor, mensagem_t *mensagem, msg_modo_t modo);



int msg_destroy(void);

#endif
