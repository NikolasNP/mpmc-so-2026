/* Testes do consumidor e do modulo consumo (integrante 5).
 * Usa IPC real (filas do modulo msg + shm/sem do modulo consumo).
 * Rodar com: make test-consumidor */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "common.h"
#include "consumidor.h"
#include "consumo.h"
#include "msg_mod.h"

static int falhas = 0;

#define CHECA(cond, nome) do {                                   \
        if (cond) printf("  ok   %s\n", nome);                   \
        else { printf("  FALHA %s (linha %d)\n", nome, __LINE__); falhas++; } \
    } while (0)

static void pausa_ms(long ms) {
    struct timespec t = { ms / 1000, (ms % 1000) * 1000000L };
    nanosleep(&t, NULL);
}

static void envia(int idx, int n) {
    for (int i = 1; i <= n; i++) {
        mensagem_t m = { getpid(), i, { 0, 0 } };
        clock_gettime(CLOCK_REALTIME, &m.envio);
        msg_send(idx, &m, MSG_BLOQUEANTE);
    }
}

/* conta confirmacoes ja pendentes para este processo, sem bloquear */
static int confirmacoes_pendentes(void) {
    sigset_t s;
    struct timespec zero = { 0, 0 };
    int n = 0;
    sigemptyset(&s);
    sigaddset(&s, CONSUMO_SINAL_ACK);
    while (sigtimedwait(&s, NULL, &zero) >= 0) n++;
    return n;
}

static void silencia_stdout(void) {
    if (!freopen("/dev/null", "w", stdout)) _exit(99);
}

static void teste_ack2_com_falta(void) {
    printf("consome com ack=2 e mensagens insuficientes\n");
    envia(1, 3);
    pid_t c = fork();
    if (c == 0) { silencia_stdout(); _exit(consumidor_executar(PARADIGMA_MSG, 1, 5, 2)); }
    int st;
    waitpid(c, &st, 0);
    CHECA(WIFEXITED(st) && WEXITSTATUS(st) == 3, "retorna 3 consumidas de 5");
    CHECA(consumo_total(1) == 3, "contador da estrutura 1 = 3");
    CHECA(confirmacoes_pendentes() == 3, "produtor recebeu 3 confirmacoes");
}

static void teste_ack1_bloqueia(void) {
    printf("consome com ack=1 bloqueia ate chegar mensagem\n");
    pid_t c = fork();
    if (c == 0) { silencia_stdout(); _exit(consumidor_executar(PARADIGMA_MSG, 2, 2, 1)); }
    pausa_ms(200);
    CHECA(waitpid(c, NULL, WNOHANG) == 0, "consumidor continua bloqueado com fila vazia");
    envia(2, 1);
    pausa_ms(200);
    CHECA(waitpid(c, NULL, WNOHANG) == 0, "continua bloqueado com 1 de 2");
    envia(2, 1);
    int st;
    waitpid(c, &st, 0);
    CHECA(WIFEXITED(st) && WEXITSTATUS(st) == 2, "termina apos 2 mensagens");
    CHECA(consumo_total(2) == 2, "contador da estrutura 2 = 2");
    confirmacoes_pendentes();
}

static void teste_produtor_espera_ack(void) {
    printf("produtor espera confirmacao de todas as mensagens\n");
    pid_t prod = fork();
    if (prod == 0) {
        consumo_preparar_confirmacao();
        envia(1, 4);
        _exit(consumo_aguardar_confirmacoes(4) == 4 ? 0 : 1);
    }
    pausa_ms(200);
    CHECA(waitpid(prod, NULL, WNOHANG) == 0, "produtor bloqueado sem consumo");
    pid_t c = fork();
    if (c == 0) { silencia_stdout(); _exit(consumidor_executar(PARADIGMA_MSG, 1, 2, 1)); }
    waitpid(c, NULL, 0);
    pausa_ms(200);
    CHECA(waitpid(prod, NULL, WNOHANG) == 0, "ainda bloqueado com 2 de 4 consumidas");
    c = fork();
    if (c == 0) { silencia_stdout(); _exit(consumidor_executar(PARADIGMA_MSG, 1, 2, 1)); }
    waitpid(c, NULL, 0);
    int st;
    alarm(5);
    waitpid(prod, &st, 0);
    alarm(0);
    CHECA(WIFEXITED(st) && WEXITSTATUS(st) == 0, "produtor liberado apos 4 confirmacoes");
}

static void teste_concorrencia(void) {
    printf("consumidores concorrentes na mesma estrutura\n");
    enum { N_CONS = 4, POR_CONS = 250 };
    long antes = consumo_total(3);
    pid_t filhos[N_CONS];
    for (int i = 0; i < N_CONS; i++) {
        filhos[i] = fork();
        if (filhos[i] == 0) { silencia_stdout(); _exit(consumidor_executar(PARADIGMA_MSG, 3, POR_CONS, 1) == POR_CONS ? 0 : 1); }
    }
    envia(3, N_CONS * POR_CONS);
    int ok = 1;
    for (int i = 0; i < N_CONS; i++) {
        int st;
        waitpid(filhos[i], &st, 0);
        if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) ok = 0;
    }
    CHECA(ok, "todos consumiram sua parte");
    CHECA(consumo_total(3) - antes == N_CONS * POR_CONS, "contador sem condicao de corrida (1000)");
    confirmacoes_pendentes();
}

static void teste_vez_do_consumidor(void) {
    printf("consumidores na mesma estrutura sao atendidos em ordem\n");
    pid_t c1 = fork();
    if (c1 == 0) { silencia_stdout(); _exit(consumidor_executar(PARADIGMA_MSG, 2, 2, 1)); }
    pausa_ms(100);
    pid_t c2 = fork();
    if (c2 == 0) { silencia_stdout(); _exit(consumidor_executar(PARADIGMA_MSG, 2, 2, 1)); }
    pausa_ms(100);

    pid_t c3 = fork();   /* ack=2 com a estrutura ocupada: nao espera */
    if (c3 == 0) { silencia_stdout(); _exit(consumidor_executar(PARADIGMA_MSG, 2, 1, 2)); }
    int st;
    waitpid(c3, &st, 0);
    CHECA(WIFEXITED(st) && WEXITSTATUS(st) == 0, "ack=2 com estrutura ocupada consome 0");

    envia(2, 3);
    waitpid(c1, &st, 0);
    CHECA(WIFEXITED(st) && WEXITSTATUS(st) == 2, "primeiro consumidor leva as 2 primeiras");
    pausa_ms(200);
    CHECA(waitpid(c2, NULL, WNOHANG) == 0, "segundo espera com 1 de 2 (sem dividir e travar)");
    envia(2, 1);
    waitpid(c2, &st, 0);
    CHECA(WIFEXITED(st) && WEXITSTATUS(st) == 2, "segundo termina com a 4a mensagem");
    confirmacoes_pendentes();
}

static void teste_erros(void) {
    printf("erros de parametro e de estrutura\n");
    CHECA(consumidor_executar(PARADIGMA_MSG, 9, 1, 2) == -1, "estrutura inexistente");
    CHECA(consumidor_executar(PARADIGMA_MSG, 1, 0, 2) == -1, "n_msgs = 0");
    CHECA(consumidor_executar(PARADIGMA_MSG, 1, 1, 3) == -1, "ack invalido");
    CHECA(consumo_registrar(0) == -1 && errno == ENOENT, "registrar indice 0");
    CHECA(consumo_init(3) == -1 && errno == EALREADY, "init duplicado");
}

static void teste_destroy(void) {
    printf("remocao dos recursos\n");
    pid_t c = fork();
    if (c == 0) _exit(consumo_destroy() == -1 && errno == EPERM ? 0 : 1);
    int st;
    waitpid(c, &st, 0);
    CHECA(WIFEXITED(st) && WEXITSTATUS(st) == 0, "filho nao pode remover (EPERM)");
    CHECA(consumo_destroy() == 0, "pai remove");
    CHECA(consumo_total(1) == -1 && errno == ENODEV, "modulo inativo apos remover");
    CHECA(consumo_destroy() == 0, "remover de novo e idempotente");
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (msg_init(3) < 0 || consumo_init(3) < 0) { perror("init"); return 1; }

    teste_ack2_com_falta();
    teste_ack1_bloqueia();
    teste_produtor_espera_ack();
    teste_concorrencia();
    teste_vez_do_consumidor();
    teste_erros();
    teste_destroy();

    msg_destroy();
    printf("\n%s (%d falha(s))\n", falhas ? "FALHOU" : "TUDO OK", falhas);
    return falhas ? 1 : 0;
}
