#include "msg_mod.h"

#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <sys/msg.h>
#include <unistd.h>

typedef enum {
    MSG_INATIVO,
    MSG_ATIVO,
    MSG_LIMPEZA_PENDENTE
} msg_estado_t;

typedef struct {
    int *filas;
    int quantidade;
    pid_t proprietario;
    msg_estado_t estado;
} msg_contexto_t;

/* Copiado por fork; apenas o pai altera o ciclo de vida dos recursos. */
static msg_contexto_t contexto;

enum { MSG_TIPO_DADOS = 1 };

/* System V lê o conteúdo imediatamente após o long inicial. */
_Static_assert(offsetof(msg_ipc_t, dado) == sizeof(long),
               "O payload IPC deve vir imediatamente apos mtype");

static int falhar(int codigo)
{
    errno = codigo;
    return -1;
}

static int remover_fila(int *identificador)
{
    if (*identificador < 0) return 0;
    if (msgctl(*identificador, IPC_RMID, NULL) < 0) {
        if (errno != EINVAL && errno != EIDRM) return -1;
    }
    *identificador = -1;
    return 0;
}

/* Tenta todas as filas. Preserva as que falharam para uma nova tentativa. */
static int limpar_recursos(void)
{
    int primeiro_erro = 0;
    contexto.estado = MSG_LIMPEZA_PENDENTE;
    for (int i = 0; i < contexto.quantidade; i++) {
        if (remover_fila(&contexto.filas[i]) < 0 && primeiro_erro == 0) {
            primeiro_erro = errno;
        }
    }
    if (primeiro_erro != 0) return falhar(primeiro_erro);
    free(contexto.filas);
    contexto = (msg_contexto_t){0};
    return 0;
}

static int criar_filas(int quantidade)
{
    for (int i = 0; i < quantidade; i++) {
        int identificador = msgget(IPC_PRIVATE, 0600);
        if (identificador < 0) return -1;
        contexto.filas[contexto.quantidade++] = identificador;
    }
    return 0;
}

int msg_init(int quantidade_produtores)
{
    if (quantidade_produtores <= 0) return falhar(EINVAL);
    if (contexto.estado != MSG_INATIVO) return falhar(EALREADY);

    contexto.filas = calloc((size_t)quantidade_produtores, sizeof *contexto.filas);
    if (contexto.filas == NULL) return -1;
    contexto.proprietario = getpid();
    contexto.estado = MSG_LIMPEZA_PENDENTE;

    if (criar_filas(quantidade_produtores) < 0) {
        int erro_criacao = errno;
        limpar_recursos();
        return falhar(erro_criacao);
    }
    contexto.estado = MSG_ATIVO;
    return 0;
}

int msg_destroy(void)
{
    if (contexto.estado == MSG_INATIVO) return 0;
    if (contexto.proprietario != getpid()) return falhar(EPERM);
    return limpar_recursos();
}

static int validar_operacao(int produtor, const void *mensagem, msg_modo_t modo)
{
    if (contexto.estado != MSG_ATIVO) return falhar(ENODEV);
    if (produtor < 1 || produtor > contexto.quantidade) return falhar(ENOENT);
    if (mensagem == NULL) return falhar(EINVAL);
    if (modo != MSG_BLOQUEANTE && modo != MSG_NAO_BLOQUEANTE) return falhar(EINVAL);
    return 0;
}

static int flags_operacao(msg_modo_t modo)
{
    if (modo == MSG_NAO_BLOQUEANTE) return IPC_NOWAIT;
    return 0;
}

int msg_send(int produtor, const mensagem_t *mensagem, msg_modo_t modo)
{
    if (validar_operacao(produtor, mensagem, modo) < 0) return -1;

    /* Zerar o envelope e copiar campos evita enviar padding não inicializado. */
    msg_ipc_t envelope = {0};
    envelope.mtype = MSG_TIPO_DADOS;
    envelope.dado.pid = mensagem->pid;
    envelope.dado.seq = mensagem->seq;
    envelope.dado.envio.tv_sec = mensagem->envio.tv_sec;
    envelope.dado.envio.tv_nsec = mensagem->envio.tv_nsec;

    return msgsnd(contexto.filas[produtor - 1], &envelope,
                  sizeof envelope.dado, flags_operacao(modo));
}

int msg_receive(int produtor, mensagem_t *mensagem, msg_modo_t modo)
{
    if (validar_operacao(produtor, mensagem, modo) < 0) return -1;

    msg_ipc_t envelope = {0};
    ssize_t tamanho = msgrcv(contexto.filas[produtor - 1], &envelope,
                            sizeof envelope.dado, MSG_TIPO_DADOS,
                            flags_operacao(modo));
    if (tamanho < 0) return -1;
    /* Uma mensagem curta já saiu da fila, mas não constitui um dado válido.
     * Mensagem longa permanece na fila: MSG_NOERROR não é utilizado. */
    if ((size_t)tamanho != sizeof envelope.dado) return falhar(EPROTO);

    *mensagem = envelope.dado;
    return 0;
}
