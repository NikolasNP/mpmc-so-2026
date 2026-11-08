/* Testes do modulo shm (paradigma 1). Cada cenario roda em processo proprio,
 * com prazo de 10 s, e confere que nenhum recurso IPC sobrou. */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "shm_mod.h"

#define CHECK(cond) do { if (!(cond)) { \
    fprintf(stderr, "  falhou: %s (linha %d, errno=%d)\n", #cond, __LINE__, errno); \
    shm_destroy(); _exit(1); } } while (0)
#define CHECK_ERRNO(chamada, codigo) do { errno = 0; \
    CHECK((chamada) == -1 && errno == (codigo)); } while (0)

static mensagem_t nova(int seq)
{
    mensagem_t m;
    memset(&m, 0, sizeof m);
    m.pid = getpid();
    m.seq = seq;
    clock_gettime(CLOCK_REALTIME, &m.envio);
    return m;
}

static void espera_ms(long ms)
{
    struct timespec t = { ms / 1000, (ms % 1000) * 1000000L };
    nanosleep(&t, NULL);
}

static int enche(int produtor)
{
    int n = 0;
    mensagem_t m = nova(0);
    while (shm_send(produtor, &m, SHM_NAO_BLOQUEANTE) == 0) n++;
    return n;
}

static int contar_linhas(const char *arquivo)
{
    FILE *f = fopen(arquivo, "r");
    int n = 0, c;
    if (f == NULL) return -1;
    while ((c = fgetc(f)) != EOF) if (c == '\n') n++;
    fclose(f);
    return n;
}

/* ---------- cenarios ---------- */

static void t_init_argumentos(void)
{
    CHECK_ERRNO(shm_init(0), EINVAL);
    CHECK_ERRNO(shm_init(-3), EINVAL);
    CHECK(shm_get_total() == 0);
    CHECK(shm_init(3) == 0);
    CHECK(shm_get_total() == 3);
    CHECK_ERRNO(shm_init(2), EALREADY);
    CHECK(shm_destroy() == 0);
    CHECK(shm_get_total() == 0);
}

static void t_validacao(void)
{
    mensagem_t m = nova(1), saida = nova(9);

    CHECK_ERRNO(shm_send(1, &m, SHM_BLOQUEANTE), ENODEV);      /* antes do init */
    CHECK_ERRNO(shm_receive(1, &saida, SHM_BLOQUEANTE), ENODEV);
    CHECK(shm_init(2) == 0);
    CHECK_ERRNO(shm_send(0, &m, SHM_BLOQUEANTE), ENOENT);
    CHECK_ERRNO(shm_send(3, &m, SHM_BLOQUEANTE), ENOENT);
    CHECK_ERRNO(shm_receive(-1, &saida, SHM_BLOQUEANTE), ENOENT);
    CHECK_ERRNO(shm_send(1, NULL, SHM_BLOQUEANTE), EINVAL);
    CHECK_ERRNO(shm_receive(1, NULL, SHM_BLOQUEANTE), EINVAL);
    CHECK_ERRNO(shm_send(1, &m, (shm_modo_t)7), EINVAL);
    CHECK_ERRNO(shm_total_consumido(3), ENOENT);
    CHECK(shm_destroy() == 0);
    CHECK_ERRNO(shm_send(1, &m, SHM_BLOQUEANTE), ENODEV);      /* depois do destroy */
}

static void t_fifo_e_campos(void)
{
    mensagem_t m, r;

    CHECK(shm_init(2) == 0);
    for (int i = 1; i <= 5; i++) { m = nova(i); CHECK(shm_send(2, &m, SHM_BLOQUEANTE) == 0); }
    for (int i = 1; i <= 5; i++) {
        CHECK(shm_receive(2, &r, SHM_BLOQUEANTE) == 0);
        CHECK(r.seq == i && r.pid == getpid());
        CHECK(r.envio.tv_sec > 0);
    }
    CHECK(shm_total_consumido(2) == 5 && shm_total_consumido(1) == 0);
    CHECK(shm_destroy() == 0);
}

static void t_vazio_e_cheio_sem_bloqueio(void)
{
    mensagem_t m = nova(1), r = nova(77);
    int capacidade;

    CHECK(shm_init(2) == 0);
    CHECK_ERRNO(shm_receive(1, &r, SHM_NAO_BLOQUEANTE), ENOMSG);
    CHECK(r.seq == 77);                                         /* saida preservada */
    capacidade = enche(1);
    CHECK(capacidade > 40);                                     /* 2048 bytes ~ 84 msgs */
    CHECK_ERRNO(shm_send(1, &m, SHM_NAO_BLOQUEANTE), EAGAIN);
    CHECK(shm_send(2, &m, SHM_NAO_BLOQUEANTE) == 0);            /* outro buffer livre */
    CHECK(shm_receive(1, &r, SHM_NAO_BLOQUEANTE) == 0);
    CHECK(shm_send(1, &m, SHM_NAO_BLOQUEANTE) == 0);            /* abriu uma vaga */
    CHECK(shm_destroy() == 0);
}

static void t_circular_varias_voltas(void)
{
    mensagem_t m, r;
    int seq = 0, esperado = 1;

    CHECK(shm_init(1) == 0);
    for (int rodada = 0; rodada < 400; rodada++) {              /* >> capacidade */
        m = nova(++seq);
        CHECK(shm_send(1, &m, SHM_NAO_BLOQUEANTE) == 0);
        if (rodada % 3 == 2) {
            for (int k = 0; k < 3; k++) {
                CHECK(shm_receive(1, &r, SHM_NAO_BLOQUEANTE) == 0);
                CHECK(r.seq == esperado++);
            }
        }
    }
    CHECK(shm_destroy() == 0);
}

static void t_envio_bloqueante_destrava(void)
{
    mensagem_t m = nova(1), r;
    int status;
    pid_t filho;

    CHECK(shm_init(1) == 0);
    enche(1);
    filho = fork();
    if (filho == 0) _exit(shm_send(1, &m, SHM_BLOQUEANTE) == 0 ? 0 : 1);
    espera_ms(150);
    CHECK(waitpid(filho, &status, WNOHANG) == 0);               /* segue bloqueado */
    CHECK(shm_receive(1, &r, SHM_BLOQUEANTE) == 0);
    CHECK(waitpid(filho, &status, 0) == filho);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK(shm_destroy() == 0);
}

static void t_recebimento_bloqueante_destrava(void)
{
    mensagem_t m = nova(5), r;
    int status;
    pid_t filho;

    CHECK(shm_init(1) == 0);
    filho = fork();
    if (filho == 0) {
        mensagem_t lida;
        _exit(shm_receive(1, &lida, SHM_BLOQUEANTE) == 0 && lida.seq == 5 ? 0 : 1);
    }
    espera_ms(150);
    CHECK(waitpid(filho, &status, WNOHANG) == 0);
    CHECK(shm_send(1, &m, SHM_BLOQUEANTE) == 0);
    CHECK(waitpid(filho, &status, 0) == filho);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK(shm_receive(1, &r, SHM_NAO_BLOQUEANTE) == -1 && errno == ENOMSG);  /* o filho levou */
    CHECK(shm_total_consumido(1) == 1);
    CHECK(shm_destroy() == 0);
}

static void t_filho_nao_destroi(void)
{
    int status;
    pid_t filho;

    CHECK(shm_init(2) == 0);
    filho = fork();
    if (filho == 0) _exit((shm_destroy() == -1 && errno == EPERM) ? 0 : 1);
    CHECK(waitpid(filho, &status, 0) == filho);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK(shm_get_total() == 2);                                /* pai segue operacional */
    CHECK(shm_destroy() == 0 && shm_destroy() == 0);            /* idempotente */
}

static void t_reinicializacao(void)
{
    CHECK(shm_init(1) == 0);
    CHECK(shm_destroy() == 0);
    CHECK(shm_init(4) == 0);
    CHECK(shm_get_total() == 4);
    CHECK(shm_destroy() == 0);
}

static void t_turno_consumidor(void)
{
    int status;
    pid_t filho;

    CHECK(shm_init(2) == 0);
    CHECK(shm_consumidor_entrar(1, SHM_NAO_BLOQUEANTE) == 0);
    CHECK_ERRNO(shm_consumidor_entrar(1, SHM_NAO_BLOQUEANTE), EAGAIN);
    CHECK(shm_consumidor_entrar(2, SHM_NAO_BLOQUEANTE) == 0);   /* turno e por buffer */
    CHECK_ERRNO(shm_consumidor_entrar(1, (shm_modo_t)9), EINVAL);
    CHECK_ERRNO(shm_consumidor_entrar(5, SHM_NAO_BLOQUEANTE), ENOENT);
    CHECK(shm_consumidor_sair(1) == 0 && shm_consumidor_sair(2) == 0);
    CHECK(shm_consumidor_entrar(1, SHM_NAO_BLOQUEANTE) == 0);   /* devolvido */
    CHECK(shm_consumidor_sair(1) == 0);

    /* consumidor morto com o turno nao pode travar os demais (SEM_UNDO) */
    filho = fork();
    if (filho == 0) {
        if (shm_consumidor_entrar(1, SHM_BLOQUEANTE) < 0) _exit(1);
        raise(SIGKILL);
    }
    CHECK(waitpid(filho, &status, 0) == filho && WIFSIGNALED(status));
    CHECK(shm_consumidor_entrar(1, SHM_NAO_BLOQUEANTE) == 0);
    CHECK(shm_destroy() == 0);
}

/* 2 produtores x 4 consumidores, 1024 mensagens, 1 buffer (bem maior que a capacidade). */
#define POR_PRODUTOR 512
#define N_CONSUMIDORES 4

typedef struct { pid_t pid; int seq; } visto_t;

static void t_concorrencia(void)
{
    static unsigned char visto[2][POR_PRODUTOR + 1];
    pid_t produtores[2], consumidores[N_CONSUMIDORES];
    int canal[2], status, total = 0;
    visto_t v;

    CHECK(shm_init(1) == 0);
    CHECK(pipe(canal) == 0);
    for (int p = 0; p < 2; p++) {
        produtores[p] = fork();
        if (produtores[p] == 0) {
            for (int i = 1; i <= POR_PRODUTOR; i++) {
                mensagem_t m = nova(i);
                if (shm_send(1, &m, SHM_BLOQUEANTE) < 0) _exit(1);
            }
            _exit(0);
        }
    }
    for (int c = 0; c < N_CONSUMIDORES; c++) {
        consumidores[c] = fork();
        if (consumidores[c] == 0) {
            for (int i = 0; i < 2 * POR_PRODUTOR / N_CONSUMIDORES; i++) {
                mensagem_t r;
                visto_t reg;
                if (shm_receive(1, &r, SHM_BLOQUEANTE) < 0) _exit(1);
                reg.pid = r.pid; reg.seq = r.seq;
                if (write(canal[1], &reg, sizeof reg) != (ssize_t)sizeof reg) _exit(2);
            }
            _exit(0);
        }
    }
    for (int p = 0; p < 2; p++) {
        CHECK(waitpid(produtores[p], &status, 0) == produtores[p]);
        CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    }
    for (int c = 0; c < N_CONSUMIDORES; c++) {
        CHECK(waitpid(consumidores[c], &status, 0) == consumidores[c]);
        CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    }
    close(canal[1]);
    while (read(canal[0], &v, sizeof v) == (ssize_t)sizeof v) {
        int p = (v.pid == produtores[0]) ? 0 : (v.pid == produtores[1]) ? 1 : -1;
        CHECK(p >= 0 && v.seq >= 1 && v.seq <= POR_PRODUTOR);
        CHECK(visto[p][v.seq] == 0);                            /* nada duplicado */
        visto[p][v.seq] = 1;
        total++;
    }
    CHECK(total == 2 * POR_PRODUTOR);                           /* nada perdido */
    CHECK(shm_total_consumido(1) == 2 * POR_PRODUTOR);
    CHECK(shm_destroy() == 0);
}

/* ---------- executor: cada cenario em processo isolado ---------- */

typedef struct { const char *nome; void (*fn)(void); } cenario_t;

static const cenario_t cenarios[] = {
    { "init: argumentos e repeticao",        t_init_argumentos },
    { "validacao de estado/indice/ponteiro", t_validacao },
    { "FIFO e campos preservados",           t_fifo_e_campos },
    { "vazio/cheio sem bloqueio",            t_vazio_e_cheio_sem_bloqueio },
    { "buffer circular, varias voltas",      t_circular_varias_voltas },
    { "envio bloqueante destrava",           t_envio_bloqueante_destrava },
    { "recebimento bloqueante destrava",     t_recebimento_bloqueante_destrava },
    { "filho nao destroi; idempotente",      t_filho_nao_destroi },
    { "reinicializacao",                     t_reinicializacao },
    { "turno de consumidor + SEM_UNDO",      t_turno_consumidor },
    { "2 produtores x 4 consumidores",       t_concorrencia },
};

int main(void)
{
    int falhas = 0;
    int shm_antes = contar_linhas("/proc/sysvipc/shm");
    int sem_antes = contar_linhas("/proc/sysvipc/sem");

    for (size_t i = 0; i < sizeof cenarios / sizeof *cenarios; i++) {
        int status;
        pid_t filho;

        fflush(stdout);
        filho = fork();
        if (filho == 0) { alarm(10); cenarios[i].fn(); _exit(0); }
        waitpid(filho, &status, 0);
        if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
            printf("[OK]     %s\n", cenarios[i].nome);
        } else {
            printf("[FALHOU] %s\n", cenarios[i].nome);
            falhas++;
        }
    }
    if (shm_antes >= 0 && sem_antes >= 0) {
        int vazou = contar_linhas("/proc/sysvipc/shm") != shm_antes ||
                    contar_linhas("/proc/sysvipc/sem") != sem_antes;
        printf("[%s] nenhum segmento/semaforo IPC remanescente\n", vazou ? "FALHOU" : "OK    ");
        falhas += vazou;
    }
    printf("%s\n", falhas == 0 ? "shm: todos os testes passaram" : "shm: HOUVE FALHAS");
    return falhas == 0 ? 0 : 1;
}