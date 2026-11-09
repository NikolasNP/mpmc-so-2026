#define _POSIX_C_SOURCE 200809L

#include "../include/consumo.h"

#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/sem.h>
#include <sys/shm.h>
#include <unistd.h>

/* Linux exige que o chamador defina union semun. */
union semun {
    int              val;
    struct semid_ds *buf;
    unsigned short  *array;
};

/* Estado do modulo: preenchido no pai antes do fork e herdado pelos filhos
 * (o shmat tambem e herdado, entao os filhos ja enxergam os contadores). */
static struct {
    int    ativo;
    int    P;
    int    shmid;
    int    semid;
    long  *contadores;      /* contadores[1..P]; a posicao 0 nao e usada */
    pid_t  dono;
} ctx = { 0, 0, -1, -1, NULL, 0 };

static int falhar(int codigo) { errno = codigo; return -1; }

static int bloquear_sinal_ack(void) {
    sigset_t s;
    sigemptyset(&s);
    sigaddset(&s, CONSUMO_SINAL_ACK);
    return sigprocmask(SIG_BLOCK, &s, NULL);
}

/* Semaforos do conjunto: 0 = mutex dos contadores; 1..P = vez do
 * consumidor em cada estrutura. Operacao P/V que repete se interrompida
 * por sinal. SEM_UNDO devolve o semaforo se o processo morrer (SIGTERM no
 * shutdown) segurando-o, evitando travar os demais. */
static int sem_op(int num, int delta, int flags) {
    struct sembuf op = { (unsigned short)num, (short)delta, (short)(SEM_UNDO | flags) };
    while (semop(ctx.semid, &op, 1) < 0) {
        if (errno != EINTR) return -1;
    }
    return 0;
}

static void liberar_ipc(void) {
    if (ctx.contadores != NULL) { shmdt(ctx.contadores); ctx.contadores = NULL; }
    if (ctx.shmid >= 0) { shmctl(ctx.shmid, IPC_RMID, NULL); ctx.shmid = -1; }
    if (ctx.semid >= 0) { semctl(ctx.semid, 0, IPC_RMID); ctx.semid = -1; }
}

int consumo_init(int P) {
    union semun arg;
    unsigned short *iniciais = NULL;
    void *mem;

    if (P <= 0) return falhar(EINVAL);
    if (ctx.ativo) return falhar(EALREADY);

    ctx.shmid = shmget(IPC_PRIVATE, (size_t)(P + 1) * sizeof(long), IPC_CREAT | 0600);
    if (ctx.shmid < 0) goto erro;

    mem = shmat(ctx.shmid, NULL, 0);
    if (mem == (void *)-1) goto erro;
    ctx.contadores = mem;
    for (int i = 0; i <= P; i++) ctx.contadores[i] = 0;

    ctx.semid = semget(IPC_PRIVATE, P + 1, IPC_CREAT | 0600);
    if (ctx.semid < 0) goto erro;
    iniciais = malloc((size_t)(P + 1) * sizeof *iniciais);
    if (iniciais == NULL) goto erro;
    for (int i = 0; i <= P; i++) iniciais[i] = 1;  /* mutex e vezes livres */
    arg.array = iniciais;
    if (semctl(ctx.semid, 0, SETALL, arg) < 0) goto erro;
    free(iniciais);
    iniciais = NULL;

    if (bloquear_sinal_ack() < 0) goto erro;

    ctx.P     = P;
    ctx.dono  = getpid();
    ctx.ativo = 1;
    return 0;

erro: {
        int e = errno;
        free(iniciais);
        liberar_ipc();
        return falhar(e);
    }
}

int consumo_estruturas(void) {
    if (!ctx.ativo) return falhar(ENODEV);
    return ctx.P;
}

int consumo_registrar(int idx) {
    if (!ctx.ativo) return falhar(ENODEV);
    if (idx < 1 || idx > ctx.P) return falhar(ENOENT);

    if (sem_op(0, -1, 0) < 0) return -1;
    ctx.contadores[idx]++;
    if (sem_op(0, +1, 0) < 0) return -1;
    return 0;
}

long consumo_total(int idx) {
    long v;
    if (!ctx.ativo) return falhar(ENODEV);
    if (idx < 1 || idx > ctx.P) return falhar(ENOENT);

    if (sem_op(0, -1, 0) < 0) return -1;
    v = ctx.contadores[idx];
    if (sem_op(0, +1, 0) < 0) return -1;
    return v;
}

int consumo_entrar(int idx, int bloqueante) {
    if (!ctx.ativo) return falhar(ENODEV);
    if (idx < 1 || idx > ctx.P) return falhar(ENOENT);
    return sem_op(idx, -1, bloqueante ? 0 : IPC_NOWAIT);
}

int consumo_sair(int idx) {
    if (!ctx.ativo) return falhar(ENODEV);
    if (idx < 1 || idx > ctx.P) return falhar(ENOENT);
    return sem_op(idx, +1, 0);
}

int consumo_destroy(void) {
    if (!ctx.ativo) return 0;
    if (ctx.dono != getpid()) return falhar(EPERM);
    liberar_ipc();
    ctx.ativo = 0;
    ctx.P = 0;
    return 0;
}

int consumo_confirmar(pid_t produtor) {
    union sigval v;
    if (produtor <= 0) return falhar(EINVAL);
    v.sival_int = 1;
    return sigqueue(produtor, CONSUMO_SINAL_ACK, v);
}

int consumo_preparar_confirmacao(void) {
    return bloquear_sinal_ack();
}

int consumo_aguardar_confirmacoes(int n) {
    sigset_t s;
    siginfo_t info;
    int recebidas = 0;

    if (n < 0) return falhar(EINVAL);
    sigemptyset(&s);
    sigaddset(&s, CONSUMO_SINAL_ACK);

    while (recebidas < n) {
        if (sigwaitinfo(&s, &info) < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        /* so conta confirmacoes enviadas com sigqueue por um consumidor */
        if (info.si_code == SI_QUEUE) recebidas++;
    }
    return recebidas;
}
