#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "../include/common.h"
#include "../include/shell.h"
#include "../include/produtor.h"
#include "../include/consumidor.h"
#include "../include/msg_mod.h"

#include "../include/shm_mod.h"
#include "../include/consumo.h"

#define MAX_FILHOS 4096



typedef struct {
    pid_t pid;
    char  tipo;
    int   idx;
    struct timespec inicio, fim;
    volatile sig_atomic_t ativo;
} filho_t;

static filho_t filhos[MAX_FILHOS];
static int n_filhos = 0;

static int P, paradigma;
static struct timespec inicio_mpmc;
static volatile sig_atomic_t encerrar = 0;

static double segundos(struct timespec a, struct timespec b) {
    return (b.tv_sec - a.tv_sec) + (b.tv_nsec - a.tv_nsec) / 1e9;
}





static void recolhe_filhos(void) {
    int errno_salvo = errno;
    pid_t pid;
    while ((pid = waitpid(-1, NULL, WNOHANG)) > 0) {
        for (int i = 0; i < n_filhos; i++) {
            if (filhos[i].pid == pid && filhos[i].ativo) {
                clock_gettime(CLOCK_MONOTONIC, &filhos[i].fim);
                filhos[i].ativo = 0;
                break;
            }
        }
    }
    errno = errno_salvo;
}

static void trata_sigchld(int sig) { (void)sig; recolhe_filhos(); }


static void trata_sigint(int sig)  { (void)sig; encerrar = 1; }

static void instala_sinais(void) {
    struct sigaction sa;


    memset(&sa, 0, sizeof sa);
    sa.sa_handler = trata_sigchld;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    sigaction(SIGCHLD, &sa, NULL);


    memset(&sa, 0, sizeof sa);
    sa.sa_handler = trata_sigint;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);
}



static void lanca_filho(char tipo, int idx, int n_msgs, int ack) {
    sigset_t bloq, antigo;
    pid_t pid;

    if (n_filhos >= MAX_FILHOS) {
        printf("erro: tabela de processos cheia (%d)\n", MAX_FILHOS);
        return;
    }



    sigemptyset(&bloq);
    sigaddset(&bloq, SIGCHLD);
    sigprocmask(SIG_BLOCK, &bloq, &antigo);

    fflush(stdout);
    pid = fork();

    if (pid < 0) {
        perror("fork");
        sigprocmask(SIG_SETMASK, &antigo, NULL);
        return;
    }

    if (pid == 0) {
        struct sigaction sa;
        memset(&sa, 0, sizeof sa);
        sigemptyset(&sa.sa_mask);

        sa.sa_handler = SIG_DFL;
        sigaction(SIGCHLD, &sa, NULL);
        sigaction(SIGTERM, &sa, NULL);
        sa.sa_handler = SIG_IGN;
        sigaction(SIGINT, &sa, NULL);
        sigprocmask(SIG_SETMASK, &antigo, NULL);

        if (tipo == 'P') produtor_executar(P, paradigma, idx, n_msgs, ack);
        else             consumidor_executar(paradigma, idx, n_msgs, ack);

        fflush(stdout);
        _exit(0);
    }


    filhos[n_filhos].pid  = pid;
    filhos[n_filhos].tipo = tipo;
    filhos[n_filhos].idx  = idx;
    clock_gettime(CLOCK_MONOTONIC, &filhos[n_filhos].inicio);
    filhos[n_filhos].ativo = 1;
    n_filhos++;

    sigprocmask(SIG_SETMASK, &antigo, NULL);
    printf("%s lancado (pid %d)\n", tipo == 'P' ? "produtor" : "consumidor", pid);
}





static int limpar_filas_msg(void) {
    if (paradigma != PARADIGMA_MSG) return EXIT_SUCCESS;
    if (msg_destroy() == 0) return EXIT_SUCCESS;

    perror("msg_destroy");
    if (msg_destroy() < 0) perror("msg_destroy (nova tentativa)");
    return EXIT_FAILURE;
}

static int inicializar_filas_msg(void) {
    if (paradigma != PARADIGMA_MSG) return EXIT_SUCCESS;
    if (msg_init(P) == 0) return EXIT_SUCCESS;

    perror("msg_init");
    limpar_filas_msg();
    return EXIT_FAILURE;
}


static int limpar_shm(void) {
    if (paradigma != PARADIGMA_SHM) return EXIT_SUCCESS;
    if (shm_destroy() == 0) return EXIT_SUCCESS;

    perror("shm_destroy");
    if (shm_destroy() < 0) perror("shm_destroy (nova tentativa)");
    return EXIT_FAILURE;
}

static int inicializar_shm(void) {
    if (paradigma != PARADIGMA_SHM) return EXIT_SUCCESS;
    if (shm_init(P) == 0) return EXIT_SUCCESS;

    perror("shm_init");
    limpar_shm();
    return EXIT_FAILURE;
}

static int shutdown_sistema(void) {



    sigset_t bloq;
    struct timespec agora;


    sigemptyset(&bloq);
    sigaddset(&bloq, SIGCHLD);
    sigprocmask(SIG_BLOCK, &bloq, NULL);

    recolhe_filhos();

    for (int i = 0; i < n_filhos; i++) {
        if (!filhos[i].ativo) continue;
        kill(filhos[i].pid, SIGTERM);
        waitpid(filhos[i].pid, NULL, 0);
        clock_gettime(CLOCK_MONOTONIC, &filhos[i].fim);
        filhos[i].ativo = 0;
    }

    printf("\n--- tempo de execucao dos processos ---\n");
    for (int i = 0; i < n_filhos; i++)
        printf("%s pid=%d estrutura=%d: %.3f s\n",
               filhos[i].tipo == 'P' ? "produtor  " : "consumidor",
               filhos[i].pid, filhos[i].idx,
               segundos(filhos[i].inicio, filhos[i].fim));

    printf("\n--- mensagens consumidas por estrutura ---\n");

    for (int i = 1; i <= P; i++)
        printf("estrutura %d: %ld mensagens consumidas\n", i, consumo_total(i));
    if (consumo_destroy() < 0) perror("consumo_destroy");

    int resultado_limpeza = limpar_filas_msg();
    if (limpar_shm() != EXIT_SUCCESS) resultado_limpeza = EXIT_FAILURE;

    clock_gettime(CLOCK_MONOTONIC, &agora);
    printf("mpmc: tempo de operacao %.3f s\n", segundos(inicio_mpmc, agora));
    return resultado_limpeza;
}



static int le_inteiro(const char *s, int *out) {
    char *fim;
    long v = strtol(s, &fim, 10);
    if (fim == s || *fim != '\0' || v < 1 || v > 100000) return -1;
    *out = (int)v;
    return 0;
}

int main(int argc, char **argv) {
    comando_t cmd;

    if (argc != 3 || le_inteiro(argv[1], &P) != 0 ||
        le_inteiro(argv[2], &paradigma) != 0 ||
        (paradigma != PARADIGMA_SHM && paradigma != PARADIGMA_MSG)) {
        fprintf(stderr, "Uso: %s p paradigma\n"
                        "  p        numero de produtores (>= 1)\n"
                        "  paradigma 1 = memoria compartilhada, 2 = troca de mensagens\n",
                argv[0]);
        return 1;
    }

    clock_gettime(CLOCK_MONOTONIC, &inicio_mpmc);
    instala_sinais();

        if (inicializar_shm() != EXIT_SUCCESS) return EXIT_FAILURE;
    if (inicializar_filas_msg() != EXIT_SUCCESS) {
        limpar_shm();
        return EXIT_FAILURE;
    }


    if (consumo_init(P) < 0) {
        perror("consumo_init");
        limpar_filas_msg();
        limpar_shm();
        return EXIT_FAILURE;
    }

    printf("mpmc: %d estrutura(s), paradigma %d (%s)\n", P, paradigma,
           paradigma == PARADIGMA_SHM ? "memoria compartilhada" : "troca de mensagens");

    while (!encerrar) {
        int r = shell_ler(&cmd, P, paradigma);

        if (r == SHELL_EOF) { printf("\n"); break; }
        if (r == SHELL_INTR) continue;

        if (cmd.tipo == CMD_SHUTDOWN) break;
        if (cmd.tipo == CMD_ERRO)     printf("erro: %s\n", cmd.erro);
        else if (cmd.tipo == CMD_PRODUZ)
            lanca_filho('P', cmd.idx, cmd.n_msgs, cmd.ack);
        else if (cmd.tipo == CMD_CONSOME)
            lanca_filho('C', cmd.idx, cmd.n_msgs, cmd.ack);
    }

    if (encerrar) printf("\n(Ctrl+C) encerrando...\n");
    return shutdown_sistema();
}
