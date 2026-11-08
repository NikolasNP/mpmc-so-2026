#ifndef MSG_MOD_H
#define MSG_MOD_H

#include "common.h"

/* Bloqueio da operação IPC; não representa o ack do comando do shell. */
typedef enum {
    MSG_BLOQUEANTE,
    MSG_NAO_BLOQUEANTE
} msg_modo_t;

/* Todas as funções retornam 0 em sucesso ou -1, com errno, em erro.
 * Inicializar no pai antes de fork. Os filhos herdam acesso às filas.
 * Estado privado ao módulo; uso por processos, não por threads concorrentes. */
/* Cria filas 1..P, exclusivas desta execução, com permissão 0600.
 * EINVAL: P <= 0; EALREADY: já inicializado ou com limpeza pendente.
 * Falha parcial preserva errno da criação e tenta remover tudo que criou. */
int msg_init(int quantidade_produtores);
/* Transporta uma mensagem sem alterar seus campos. Índices válidos: 1..P.
 * ENODEV: módulo não operacional; ENOENT: índice inexistente;
 * EINVAL: ponteiro/modo inválido. Preserva erros do IPC, incluindo EAGAIN
 * (fila cheia sem bloqueio), EINTR e erros de fila removida. */
int msg_send(int produtor, const mensagem_t *mensagem, msg_modo_t modo);
/* Retira uma mensagem de dados (tipo 1). Mesma validação de msg_send.
 * Preserva *mensagem em falha. ENOMSG: vazia sem bloqueio; EINTR: interrompida;
 * EPROTO: mensagem curta consumida; E2BIG: mensagem longa mantida na fila.
 * Não trunca e não repete operações interrompidas. */
int msg_receive(int produtor, mensagem_t *mensagem, msg_modo_t modo);
/* Somente o pai inicializador pode remover: filhos recebem EPERM.
 * Idempotente. Tenta todas as filas; preserva falhas para nova tentativa.
 * Não chamar em handler de sinal; executar no fluxo normal de shutdown. */
int msg_destroy(void);

#endif
