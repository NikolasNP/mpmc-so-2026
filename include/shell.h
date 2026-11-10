#ifndef SHELL_H
#define SHELL_H


typedef enum {
    CMD_VAZIO,
    CMD_PRODUZ,
    CMD_CONSOME,
    CMD_SHUTDOWN,
    CMD_ERRO
} cmd_tipo_t;

typedef struct {
    cmd_tipo_t tipo;
    int  idx;
    int  n_msgs;
    int  ack;
    char erro[128];
} comando_t;


#define SHELL_OK    1
#define SHELL_EOF   0
#define SHELL_INTR -1



int shell_ler(comando_t *cmd, int P, int paradigma);

#endif
