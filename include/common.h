#ifndef COMMON_H
#define COMMON_H

#include <sys/types.h>
#include <time.h>

#define SHM_SIZE   2048     
#define MAX_MSGS   1024
#define CHAVE_BASE 0x1A00   

#define PARADIGMA_SHM 1
#define PARADIGMA_MSG 2


typedef struct {
    pid_t           pid;      /* PID do emissor, preenchido pelo produtor. */
    int             seq;      /* Sequência relativa ao processo emissor. */
    struct timespec envio;    /* Horário de envio, preenchido pelo produtor. */
} mensagem_t;


typedef struct {
    long       mtype;         /* Tipo IPC positivo; não integra o tamanho do payload. */
    mensagem_t dado;
} msg_ipc_t;

#endif
