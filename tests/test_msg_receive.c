#include "msg_test.h"
#include <string.h>
#include <unistd.h>

static void receives_reference_payload(void)
{
    CHECK(msg_init(2) == 0);
    for (int sequence = 1; sequence <= 3; sequence++) {
        msg_ipc_t source = { .mtype = 1, .dado = test_message(sequence) };
        CHECK(__real_msgsnd(test_queue(1), &source, sizeof source.dado, 0) == 0);
    }
    mensagem_t received = test_message(99);
    CHECK_ERROR(msg_receive(1, &received, MSG_NAO_BLOQUEANTE), ENOMSG);
    for (int sequence = 1; sequence <= 3; sequence++) {
        CHECK(msg_receive(2, &received, MSG_NAO_BLOQUEANTE) == 0);
        mensagem_t expected = test_message(sequence);
        test_equal_message(&received, &expected);
    }
    CHECK(msg_destroy() == 0);
}

static void rejects_invalid_arguments(void)
{
    mensagem_t received = test_message(99);
    CHECK_ERROR(msg_receive(1, &received, MSG_BLOQUEANTE), ENODEV);
    CHECK(msg_init(2) == 0);
    CHECK_ERROR(msg_receive(0, &received, MSG_BLOQUEANTE), ENOENT);
    CHECK_ERROR(msg_receive(-1, &received, MSG_BLOQUEANTE), ENOENT);
    CHECK_ERROR(msg_receive(3, &received, MSG_BLOQUEANTE), ENOENT);
    CHECK_ERROR(msg_receive(1, NULL, MSG_BLOQUEANTE), EINVAL);
    CHECK_ERROR(msg_receive(1, &received, (msg_modo_t)99), EINVAL);
    mensagem_t expected = test_message(99);
    test_equal_message(&received, &expected);
    CHECK(msg_destroy() == 0);
}

static void preserves_output_on_empty(void)
{
    CHECK(msg_init(1) == 0);
    mensagem_t received = test_message(99);
    mensagem_t expected = received;
    CHECK_ERROR(msg_receive(1, &received, MSG_NAO_BLOQUEANTE), ENOMSG);
    test_equal_message(&received, &expected);
    CHECK(msg_destroy() == 0);
}

static void rejects_pending_cleanup(void)
{
    CHECK(msg_init(1) == 0);
    test_fail_removal(test_queue(0), 1);
    CHECK_ERROR(msg_destroy(), EACCES);
    mensagem_t received = test_message(99);
    CHECK_ERROR(msg_receive(1, &received, MSG_BLOQUEANTE), ENODEV);
    CHECK(msg_destroy() == 0);
}

static void rejects_short_payload(void)
{
    CHECK(msg_init(1) == 0);
    msg_ipc_t source = { .mtype = 1, .dado = test_message(1) };
    CHECK(__real_msgsnd(test_queue(0), &source, 1, 0) == 0);
    mensagem_t received = test_message(99);
    mensagem_t expected = received;
    CHECK_ERROR(msg_receive(1, &received, MSG_NAO_BLOQUEANTE), EPROTO);
    test_equal_message(&received, &expected);
    CHECK_ERROR(msg_receive(1, &received, MSG_NAO_BLOQUEANTE), ENOMSG);
    CHECK(msg_destroy() == 0);
}

static void rejects_oversize_without_truncation(void)
{
    CHECK(msg_init(1) == 0);
    struct {
        long type;
        unsigned char payload[sizeof(mensagem_t) + 1];
    } source = { .type = 1, .payload = {0} };
    CHECK(__real_msgsnd(test_queue(0), &source, sizeof source.payload, 0) == 0);
    mensagem_t received = test_message(99);
    mensagem_t expected = received;
    CHECK_ERROR(msg_receive(1, &received, MSG_NAO_BLOQUEANTE), E2BIG);
    test_equal_message(&received, &expected);
    struct msqid_ds info;
    CHECK(__real_msgctl(test_queue(0), IPC_STAT, &info) == 0);
    CHECK(info.msg_qnum == 1);
    CHECK(msg_destroy() == 0);
}

static void selects_only_data_type(void)
{
    CHECK(msg_init(1) == 0);
    msg_ipc_t source = { .mtype = 2, .dado = test_message(1) };
    CHECK(__real_msgsnd(test_queue(0), &source, sizeof source.dado, 0) == 0);
    mensagem_t received;
    CHECK_ERROR(msg_receive(1, &received, MSG_NAO_BLOQUEANTE), ENOMSG);
    CHECK(msg_destroy() == 0);
}

static void run_blocked_receiver(int remove_queue)
{
    CHECK(msg_init(1) == 0);
    int ready[2], done[2];
    CHECK(pipe(ready) == 0);
    CHECK(pipe(done) == 0);
    mensagem_t expected = test_message(1);
    pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        close(ready[0]);
        close(done[0]);
        test_set_ready_fd(ready[1]);
        mensagem_t received = expected;
        int result = msg_receive(1, &received, MSG_BLOQUEANTE);
        if (remove_queue) {
            CHECK(result == -1);
            CHECK(errno == EIDRM || errno == EINVAL);
        } else {
            CHECK(result == 0);
        }
        test_equal_message(&received, &expected);
        CHECK(write(done[1], "R", 1) == 1);
        _exit(0);
    }
    close(ready[1]);
    close(done[1]);
    test_read_ready(ready[0]);
    test_assert_waiting(done[0]);
    if (remove_queue) {
        CHECK(msg_destroy() == 0);
    } else {
        CHECK(msg_send(1, &expected, MSG_BLOQUEANTE) == 0);
    }
    test_read_ready(done[0]);
    test_wait_success(child);
    close(ready[0]);
    close(done[0]);
    CHECK(msg_destroy() == 0);
}

static void waits_for_message(void) { run_blocked_receiver(0); }
static void wakes_after_removal(void) { run_blocked_receiver(1); }

static void reports_interruption(void)
{
    CHECK(msg_init(1) == 0);
    mensagem_t received = test_message(99);
    mensagem_t expected = received;
    test_start_interrupts();
    CHECK_ERROR(msg_receive(1, &received, MSG_BLOQUEANTE), EINTR);
    test_stop_interrupts();
    test_equal_message(&received, &expected);
    CHECK(msg_destroy() == 0);
}

static void reports_removed_queue(void)
{
    CHECK(msg_init(1) == 0);
    CHECK(__real_msgctl(test_queue(0), IPC_RMID, NULL) == 0);
    mensagem_t received = test_message(99);
    mensagem_t expected = received;
    CHECK(msg_receive(1, &received, MSG_NAO_BLOQUEANTE) == -1);
    CHECK(errno == EINVAL || errno == EIDRM);
    test_equal_message(&received, &expected);
    CHECK(msg_destroy() == 0);
}

int main(void)
{
    const test_case cases[] = {
        { "recebe payload de referencia, FIFO e isola filas", receives_reference_payload },
        { "valida recebimento sem alterar saida", rejects_invalid_arguments },
        { "fila vazia retorna ENOMSG e preserva saida", preserves_output_on_empty },
        { "impede recebimento durante limpeza pendente", rejects_pending_cleanup },
        { "payload curto retorna EPROTO", rejects_short_payload },
        { "payload longo retorna E2BIG sem truncar", rejects_oversize_without_truncation },
        { "seleciona somente mensagens de dados", selects_only_data_type },
        { "recebimento bloqueia ate chegar mensagem", waits_for_message },
        { "recebimento bloqueado acorda apos remocao", wakes_after_removal },
        { "recebimento propaga EINTR", reports_interruption },
        { "recebimento reporta fila removida", reports_removed_queue }
    };
    return test_run(cases, sizeof cases / sizeof cases[0]);
}
