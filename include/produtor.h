#ifndef PRODUTOR_H
#define PRODUTOR_H

#include "common.h"

/* Executa a logica do comando produz, roteando para a memoria compartilhada (1) ou fila (2) */
int produtor_executar(int P, int paradigma, int p_idx, int n_msgs, int ack);

#endif