#ifndef CONSUMIDOR_H
#define CONSUMIDOR_H

#include "common.h"

/*
 * Executa o comando "consome p n_msgs ack" (roda no processo filho criado
 * pelo mpmc).
 *
 *   paradigma  PARADIGMA_SHM (1) ou PARADIGMA_MSG (2)
 *   idx        estrutura de onde consumir (1..P)
 *   n_msgs     quantidade pedida (1..1024)
 *   ack        1 = bloqueia ate haver n_msgs mensagens
 *              2 = nao bloqueia; se faltar mensagem, imprime erro com o
 *                  numero de mensagens efetivamente consumidas
 *
 * Cada mensagem consumida e somada ao contador da estrutura (consumo.h) e
 * confirmada ao produtor que a enviou (sinal de ack).
 *
 * Retorna o numero de mensagens consumidas (pode ser < n_msgs com ack=2),
 * ou -1 em erro de comunicacao/parametro.
 *
 * Requer consumo_init() e msg_init()/shm_init() feitos no pai antes do fork.
 */
int consumidor_executar(int paradigma, int idx, int n_msgs, int ack);

#endif
