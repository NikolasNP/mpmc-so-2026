#ifndef SHELL_H
#define SHELL_H

/* Tipos de comando reconhecidos pelo interpretador */
typedef enum {
    CMD_VAZIO,      /* linha em branco */
    CMD_PRODUZ,
    CMD_CONSOME,
    CMD_SHUTDOWN,
    CMD_ERRO        /* comando invalido; a mensagem esta em 'erro' */
} cmd_tipo_t;

typedef struct {
    cmd_tipo_t tipo;
    int  idx;        /* p: estrutura (produz: 0..P, consome: 1..P) */
    int  n_msgs;     /* 1..1024 */
    int  ack;        /* 1 = espera, 2 = nao espera */
    char erro[128];  /* mensagem de erro quando tipo == CMD_ERRO */
} comando_t;

/* Retornos de shell_ler */
#define SHELL_OK    1   /* leu uma linha (ver cmd->tipo) */
#define SHELL_EOF   0   /* fim da entrada (Ctrl+D) */
#define SHELL_INTR -1   /* leitura interrompida por sinal */

/* Imprime o prompt ">> ", le uma linha e preenche *cmd ja validado.
 * P e paradigma sao usados para validar o indice da estrutura. */
int shell_ler(comando_t *cmd, int P, int paradigma);

#endif
