#include "shm_mod.h"

#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/sem.h>
#include <sys/shm.h>
#include <unistd.h>

/* Conteudo de cada segmento de 2048 bytes: buffer circular. */
typedef struct {
    int        cabeca;       /* proxima posicao de leitura */
    int        cauda;        /* proxima posicao de escrita */
    long       consumidas;   /* total retirado deste buffer */
    mensagem_t slot[];       /* o resto dos SHM_SIZE bytes */
} buffer_t;

#define CAPACIDADE ((int)((SHM_SIZE - offsetof(buffer_t, slot)) / sizeof(mensagem_t)))

_Static_assert(offsetof(buffer_t, slot) + sizeof(mensagem_t) <= SHM_SIZE,
               "Ao menos uma mensagem deve caber no segmento");

/* Indices dos semaforos de cada conjunto. */
enum { SEM_MUTEX, SEM_VAGAS, SEM_ITENS, SEM_TURNO, SEM_TOTAL };

union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
};

typedef enum {
    SHM_INATIVO,
    SHM_ATIVO,
    SHM_LIMPEZA_PENDENTE
} shm_estado_t;

typedef struct {
    int       shmid;         /* -1 = nao criado (o id 0 e valido!) */
    int       semid;         /* -1 = nao criado */
    buffer_t *buf;           /* NULL = nao anexado */
} estrutura_t;

typedef struct {
    estrutura_t *estruturas;
    int          quantidade;
    pid_t        proprietario;
    shm_estado_t estado;
} shm_contexto_t;

/* Copiado por fork; apenas o pai altera o ciclo de vida dos recursos. */
static shm_contexto_t contexto;

/* ---------- auxiliares gerais ---------- */

static int falhar(int codigo)
{
    errno = codigo;
    return -1;
}

static int modo_valido(shm_modo_t modo)
{
    return modo == SHM_BLOQUEANTE || modo == SHM_NAO_BLOQUEANTE;
}

static int flags_modo(shm_modo_t modo)
{
    return modo == SHM_NAO_BLOQUEANTE ? IPC_NOWAIT : 0;
}

/* Uma unica operacao de semaforo; nao repete EINTR. */
static int sem_op(int semid, int numero, int delta, int flags)
{
    struct sembuf op = { (unsigned short)numero, (short)delta, (short)flags };
    return semop(semid, &op, 1);
}

/* Para trechos curtos (exclusao mutua): repete se um sinal interromper. */
static int sem_op_retomando(int semid, int numero, int delta, int flags)
{
    while (sem_op(semid, numero, delta, flags) < 0) {
        if (errno != EINTR) return -1;
    }
    return 0;
}

static int travar(const estrutura_t *e)
{
    return sem_op_retomando(e->semid, SEM_MUTEX, -1, SEM_UNDO);
}

static int destravar(const estrutura_t *e)
{
    return sem_op_retomando(e->semid, SEM_MUTEX, +1, SEM_UNDO);
}

/* Devolve um recurso reservado quando a operacao nao pode continuar. */
static int devolver(const estrutura_t *e, int numero)
{
    int erro = errno;
    sem_op(e->semid, numero, +1, 0);
    errno = erro;
    return -1;
}

/* ---------- validacao: estado, indice, ponteiro e modo, nessa ordem ---------- */

static estrutura_t *validar_indice(int produtor)
{
    if (contexto.estado != SHM_ATIVO) { errno = ENODEV; return NULL; }
    if (produtor < 1 || produtor > contexto.quantidade) { errno = ENOENT; return NULL; }
    return &contexto.estruturas[produtor - 1];
}

static estrutura_t *validar(int produtor, const void *dado, shm_modo_t modo)
{
    estrutura_t *e = validar_indice(produtor);
    if (e == NULL) return NULL;
    if (dado == NULL || !modo_valido(modo)) { errno = EINVAL; return NULL; }
    return e;
}

/* ---------- criacao ---------- */

static void zerar_estrutura(estrutura_t *e)
{
    e->shmid = -1;
    e->semid = -1;
    e->buf = NULL;
}

static int iniciar_semaforos(int semid)
{
    unsigned short iniciais[SEM_TOTAL] = {
        [SEM_MUTEX] = 1,
        [SEM_VAGAS] = (unsigned short)CAPACIDADE,
        [SEM_ITENS] = 0,
        [SEM_TURNO] = 1
    };
    union semun arg;
    arg.array = iniciais;
    return semctl(semid, 0, SETALL, arg);
}

static int criar_estrutura(estrutura_t *e)
{
    void *memoria;

    e->shmid = shmget(IPC_PRIVATE, SHM_SIZE, IPC_CREAT | IPC_EXCL | 0600);
    if (e->shmid < 0) return -1;
    memoria = shmat(e->shmid, NULL, 0);
    if (memoria == (void *)-1) return -1;
    e->buf = memoria;
    e->buf->cabeca = 0;
    e->buf->cauda = 0;
    e->buf->consumidas = 0;

    e->semid = semget(IPC_PRIVATE, SEM_TOTAL, IPC_CREAT | IPC_EXCL | 0600);
    if (e->semid < 0) return -1;
    return iniciar_semaforos(e->semid);
}

/* ---------- remocao ---------- */

static int ja_removido(int erro)
{
    return erro == EINVAL || erro == EIDRM;
}

/* Remove o que existir; guarda o que falhar para nova tentativa. */
static int liberar_estrutura(estrutura_t *e)
{
    int erro = 0;

    if (e->buf != NULL) {
        shmdt(e->buf);
        e->buf = NULL;
    }
    if (e->shmid >= 0) {
        if (shmctl(e->shmid, IPC_RMID, NULL) < 0 && !ja_removido(errno)) erro = errno;
        else e->shmid = -1;
    }
    if (e->semid >= 0) {
        if (semctl(e->semid, 0, IPC_RMID) < 0 && !ja_removido(errno)) {
            if (erro == 0) erro = errno;
        } else {
            e->semid = -1;
        }
    }
    return erro == 0 ? 0 : falhar(erro);
}

/* Tenta todas as estruturas. Preserva as que falharam para uma nova tentativa. */
static int limpar_recursos(void)
{
    int primeiro_erro = 0;

    contexto.estado = SHM_LIMPEZA_PENDENTE;
    for (int i = 0; i < contexto.quantidade; i++) {
        if (liberar_estrutura(&contexto.estruturas[i]) < 0 && primeiro_erro == 0)
            primeiro_erro = errno;
    }
    if (primeiro_erro != 0) return falhar(primeiro_erro);
    free(contexto.estruturas);
    contexto = (shm_contexto_t){0};
    return 0;
}

/* Falha durante shm_init: preserva o errno da criacao. */
static int desfazer_init(void)
{
    int erro = errno;
    limpar_recursos();
    errno = erro;
    return -1;
}

int shm_init(int quantidade_produtores)
{
    estrutura_t *estruturas;

    if (quantidade_produtores <= 0) return falhar(EINVAL);
    if (contexto.estado != SHM_INATIVO) return falhar(EALREADY);

    estruturas = calloc((size_t)quantidade_produtores, sizeof *estruturas);
    if (estruturas == NULL) return falhar(ENOMEM);
    for (int i = 0; i < quantidade_produtores; i++) zerar_estrutura(&estruturas[i]);

    contexto.estruturas = estruturas;
    contexto.quantidade = quantidade_produtores;
    contexto.proprietario = getpid();

    for (int i = 0; i < quantidade_produtores; i++) {
        if (criar_estrutura(&estruturas[i]) < 0) return desfazer_init();
    }
    contexto.estado = SHM_ATIVO;
    return 0;
}

int shm_destroy(void)
{
    if (contexto.estado == SHM_INATIVO) return 0;
    if (getpid() != contexto.proprietario) return falhar(EPERM);
    return limpar_recursos();
}

/* ---------- buffer circular (sempre com o mutex travado) ---------- */

static void inserir(buffer_t *b, const mensagem_t *mensagem)
{
    b->slot[b->cauda] = *mensagem;
    b->cauda = (b->cauda + 1) % CAPACIDADE;
}

static mensagem_t retirar(buffer_t *b)
{
    mensagem_t lida = b->slot[b->cabeca];
    b->cabeca = (b->cabeca + 1) % CAPACIDADE;
    b->consumidas++;
    return lida;
}

/* ---------- transporte ---------- */

int shm_send(int produtor, const mensagem_t *mensagem, shm_modo_t modo)
{
    estrutura_t *e = validar(produtor, mensagem, modo);

    if (e == NULL) return -1;
    if (sem_op(e->semid, SEM_VAGAS, -1, flags_modo(modo)) < 0) return -1;
    if (travar(e) < 0) return devolver(e, SEM_VAGAS);
    inserir(e->buf, mensagem);
    if (destravar(e) < 0) return -1;
    return sem_op(e->semid, SEM_ITENS, +1, 0);
}

int shm_receive(int produtor, mensagem_t *mensagem, shm_modo_t modo)
{
    estrutura_t *e = validar(produtor, mensagem, modo);
    mensagem_t lida;

    if (e == NULL) return -1;
    if (sem_op(e->semid, SEM_ITENS, -1, flags_modo(modo)) < 0) {
        if (errno == EAGAIN) errno = ENOMSG;
        return -1;
    }
    if (travar(e) < 0) return devolver(e, SEM_ITENS);
    lida = retirar(e->buf);
    if (destravar(e) < 0) return -1;
    *mensagem = lida;
    return sem_op(e->semid, SEM_VAGAS, +1, 0);
}

/* ---------- consultas ---------- */

int shm_get_total(void)
{
    return contexto.estado == SHM_ATIVO ? contexto.quantidade : 0;
}

long shm_total_consumido(int produtor)
{
    estrutura_t *e = validar_indice(produtor);
    long total;

    if (e == NULL) return -1;
    if (travar(e) < 0) return -1;
    total = e->buf->consumidas;
    if (destravar(e) < 0) return -1;
    return total;
}

/* ---------- turno de consumidor (opcional) ---------- */

int shm_consumidor_entrar(int produtor, shm_modo_t modo)
{
    estrutura_t *e = validar_indice(produtor);

    if (e == NULL) return -1;
    if (!modo_valido(modo)) return falhar(EINVAL);
    return sem_op(e->semid, SEM_TURNO, -1, SEM_UNDO | flags_modo(modo));
}

int shm_consumidor_sair(int produtor)
{
    estrutura_t *e = validar_indice(produtor);

    if (e == NULL) return -1;
    return sem_op_retomando(e->semid, SEM_TURNO, +1, SEM_UNDO);
}