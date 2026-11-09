#ifndef SHM_MOD_H
#define SHM_MOD_H

#include "common.h"

/* Bloqueio da operacao IPC; nao representa o ack do comando do shell. */
typedef enum {
    SHM_BLOQUEANTE,
    SHM_NAO_BLOQUEANTE
} shm_modo_t;

/* Paradigma 1: P buffers circulares em memoria compartilhada (2048 bytes cada),
 * sincronizados por semaforos System V. Mesma filosofia e mesmos codigos de
 * erro do msg_mod.h, para que produtor/consumidor tratem os dois paradigmas
 * do mesmo jeito.
 *
 * Funcoes de transporte retornam 0 em sucesso ou -1, com errno, em erro.
 * Inicializar no pai antes de fork: os filhos herdam o acesso aos buffers.
 * Estado privado ao modulo; uso por processos, nao por threads. */

/* Cria os buffers 1..P, exclusivos desta execucao, com permissao 0600.
 * EINVAL: P <= 0; EALREADY: ja inicializado ou com limpeza pendente.
 * Falha parcial preserva o errno da criacao e tenta remover tudo que criou. */
int shm_init(int quantidade_produtores);

/* Coloca uma mensagem no buffer do produtor (indices validos: 1..P), em FIFO.
 * Bloqueante: espera haver espaco. Nao bloqueante: EAGAIN se o buffer estiver cheio.
 * ENODEV: modulo nao operacional; ENOENT: indice inexistente;
 * EINVAL: ponteiro/modo invalido. EINTR: interrompida (nao repete). */
int shm_send(int produtor, const mensagem_t *mensagem, shm_modo_t modo);

/* Retira a mensagem mais antiga do buffer. Mesma validacao de shm_send.
 * Bloqueante: espera haver mensagem. Nao bloqueante: ENOMSG se estiver vazio.
 * Preserva *mensagem em falha. EINTR: interrompida (nao repete). */
int shm_receive(int produtor, mensagem_t *mensagem, shm_modo_t modo);

/* Somente o pai inicializador pode remover: filhos recebem EPERM.
 * Idempotente. Tenta todas as estruturas; preserva falhas para nova tentativa.
 * Nao chamar em handler de sinal; executar no fluxo normal de shutdown. */
int shm_destroy(void);

/* Quantidade de buffers (P) usada pelo striped do produtor; 0 se inativo. */
int shm_get_total(void);

/* Total de mensagens ja retiradas do buffer do produtor (para o shutdown).
 * Retorna -1 com errno em erro (ENODEV, ENOENT). */
long shm_total_consumido(int produtor);

/* OPCIONAL (decisao do grupo): "turno" de consumidor por buffer. Um comando
 * consome pega o turno, retira suas n_msgs e devolve; assim dois consumidores
 * nunca dividem as mensagens e travam (ex.: 1+1 com 3 mensagens e dois pedidos
 * de 2). Nao bloqueante: EAGAIN se outro consumidor esta com o turno.
 * Se o processo morrer com o turno, o kernel o devolve (SEM_UNDO). */
int shm_consumidor_entrar(int produtor, shm_modo_t modo);
int shm_consumidor_sair(int produtor);

#endif