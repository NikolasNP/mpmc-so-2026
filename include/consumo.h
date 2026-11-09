#ifndef CONSUMO_H
#define CONSUMO_H

#include <signal.h>
#include <sys/types.h>

/*
 * Modulo de contabilidade de consumo (integrante 5).
 *
 * 1) Contadores compartilhados: um segmento shm guarda, para cada estrutura
 *    1..P, quantas mensagens ja foram consumidas (nos dois paradigmas). Um
 *    semaforo (com SEM_UNDO) protege os incrementos feitos por consumidores
 *    concorrentes. O mpmc le os totais no shutdown.
 *
 * 2) Confirmacao de consumo (ack=1 do produtor): a cada mensagem consumida o
 *    consumidor envia um sinal de tempo real (SIGRTMIN, via sigqueue) para o
 *    PID gravado na mensagem. Sinais de tempo real entram em fila, entao
 *    nenhuma confirmacao se perde. O produtor espera n confirmacoes com
 *    sigwaitinfo.
 *
 * Todas as funcoes retornam 0 (ou o valor pedido) em sucesso e -1 com errno
 * em erro.
 */

/* Sinal usado nas confirmacoes. */
#define CONSUMO_SINAL_ACK (SIGRTMIN)

/* Chamar no mpmc ANTES de qualquer fork. Cria o segmento de contadores e o
 * semaforo e bloqueia CONSUMO_SINAL_ACK no processo chamador; a mascara e
 * herdada pelos filhos, assim nenhum processo do sistema morre ao receber
 * uma confirmacao que nao esperava. EINVAL: P <= 0; EALREADY: ja iniciado. */
int consumo_init(int P);

/* Numero de estruturas (P) informado em consumo_init, ou -1 se inativo.
 * Util ao produtor no modo striped (p = 0). */
int consumo_estruturas(void);

/* Soma 1 ao contador da estrutura idx (1..P). Seguro entre processos. */
int consumo_registrar(int idx);

/* Total consumido da estrutura idx (1..P), ou -1 em erro. */
long consumo_total(int idx);

/* Vez do consumidor na estrutura idx: so um comando consome por vez retira
 * mensagens de cada estrutura, entao cada consumidor recebe um bloco
 * continuo e dois consumidores nunca dividem as mensagens e travam (ex.: 3
 * mensagens e dois pedidos de 2). Os pedidos sao atendidos em ordem de
 * chegada, como no exemplo 3.2 do enunciado.
 * bloqueante = 0: retorna -1 com errno = EAGAIN se outro consumidor esta
 * com a vez. Se o processo morrer com a vez, o kernel a devolve (SEM_UNDO). */
int consumo_entrar(int idx, int bloqueante);
int consumo_sair(int idx);

/* Remove o segmento e o semaforo. So o processo que chamou consumo_init
 * pode remover (filhos recebem EPERM). Idempotente. */
int consumo_destroy(void);

/* Envia uma confirmacao ao produtor 'pid'. Falhas (produtor ja terminou,
 * limite de sinais pendentes) sao reportadas em errno, mas o consumidor
 * pode ignora-las: a mensagem ja foi consumida e contabilizada. */
int consumo_confirmar(pid_t produtor);

/* Garante que CONSUMO_SINAL_ACK esta bloqueado no processo atual. O produtor
 * deve chamar antes de enviar a primeira mensagem. */
int consumo_preparar_confirmacao(void);

/* Bloqueia ate receber n confirmacoes. Retorna n, ou -1 em erro. */
int consumo_aguardar_confirmacoes(int n);

#endif
