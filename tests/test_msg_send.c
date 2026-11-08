#include "msg_test.h"
#include <unistd.h>

static void preserves_payload_and_fifo(void)
{
    CHECK(msg_init(2) == 0);
    for (int sequence = 1; sequence <= 3; sequence++) {
        mensagem_t message = test_message(sequence);
        CHECK(msg_send(2, &message, MSG_NAO_BLOQUEANTE) == 0);
    }
    msg_ipc_t received;
    CHECK_ERROR(__real_msgrcv(test_queue(0), &received, sizeof received.dado,
                             0, IPC_NOWAIT), ENOMSG);
    for (int sequence = 1; sequence <= 3; sequence++) {
        CHECK(__real_msgrcv(test_queue(1), &received, sizeof received.dado,
                           0, IPC_NOWAIT) == sizeof received.dado);
        CHECK(received.mtype == 1);
        mensagem_t expected = test_message(sequence);
        test_equal_message(&received.dado, &expected);
    }
    CHECK(msg_destroy() == 0);
}

static void rejects_invalid_arguments(void)
{
    mensagem_t message = test_message(1);
    CHECK_ERROR(msg_send(1, &message, MSG_BLOQUEANTE), ENODEV);
    CHECK(msg_init(2) == 0);
    CHECK_ERROR(msg_send(0, &message, MSG_BLOQUEANTE), ENOENT);
    CHECK_ERROR(msg_send(-1, &message, MSG_BLOQUEANTE), ENOENT);
    CHECK_ERROR(msg_send(3, &message, MSG_BLOQUEANTE), ENOENT);
    CHECK_ERROR(msg_send(1, NULL, MSG_BLOQUEANTE), EINVAL);
    CHECK_ERROR(msg_send(1, &message, (msg_modo_t)99), EINVAL);
    CHECK(msg_destroy() == 0);
}

static void rejects_pending_cleanup(void)
{
    CHECK(msg_init(1) == 0);
    test_fail_removal(test_queue(0), 1);
    CHECK_ERROR(msg_destroy(), EACCES);
    mensagem_t message = test_message(1);
    CHECK_ERROR(msg_send(1, &message, MSG_BLOQUEANTE), ENODEV);
    CHECK(msg_destroy() == 0);
}

static void reports_full_queue(void)
{
    CHECK(msg_init(1) == 0);
    test_fill_queue(test_queue(0));
    mensagem_t message = test_message(2);
    CHECK_ERROR(msg_send(1, &message, MSG_NAO_BLOQUEANTE), EAGAIN);
    CHECK(msg_destroy() == 0);
}

static void run_blocked_sender(int remove_queue)
{
    CHECK(msg_init(1) == 0);
    test_fill_queue(test_queue(0));
    int ready[2], done[2];
    CHECK(pipe(ready) == 0);
    CHECK(pipe(done) == 0);
    pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        close(ready[0]);
        close(done[0]);
        test_set_ready_fd(ready[1]);
        mensagem_t message = test_message(2);
        int result = msg_send(1, &message, MSG_BLOQUEANTE);
        if (remove_queue) {
            CHECK(result == -1);
            CHECK(errno == EIDRM || errno == EINVAL);
        } else {
            CHECK(result == 0);
        }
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
        msg_ipc_t received;
        CHECK(__real_msgrcv(test_queue(0), &received, sizeof received.dado, 1, 0)
              == sizeof received.dado);
    }
    test_read_ready(done[0]);
    test_wait_success(child);
    close(ready[0]);
    close(done[0]);
    CHECK(msg_destroy() == 0);
}

static void waits_for_capacity(void) { run_blocked_sender(0); }
static void wakes_after_removal(void) { run_blocked_sender(1); }

static void reports_interruption(void)
{
    CHECK(msg_init(1) == 0);
    test_fill_queue(test_queue(0));
    mensagem_t message = test_message(2);
    test_start_interrupts();
    CHECK_ERROR(msg_send(1, &message, MSG_BLOQUEANTE), EINTR);
    test_stop_interrupts();
    CHECK(msg_destroy() == 0);
}

static void reports_removed_queue(void)
{
    CHECK(msg_init(1) == 0);
    CHECK(__real_msgctl(test_queue(0), IPC_RMID, NULL) == 0);
    mensagem_t message = test_message(1);
    CHECK(msg_send(1, &message, MSG_NAO_BLOQUEANTE) == -1);
    CHECK(errno == EINVAL || errno == EIDRM);
    CHECK(msg_destroy() == 0);
}

int main(void)
{
    const test_case cases[] = {
        { "envia payload exato, FIFO e isola filas", preserves_payload_and_fifo },
        { "valida envio e estado", rejects_invalid_arguments },
        { "impede envio durante limpeza pendente", rejects_pending_cleanup },
        { "retorna EAGAIN quando fila cheia", reports_full_queue },
        { "envio bloqueia ate liberar espaco", waits_for_capacity },
        { "envio bloqueado acorda apos remocao", wakes_after_removal },
        { "envio propaga EINTR", reports_interruption },
        { "envio reporta fila removida", reports_removed_queue }
    };
    return test_run(cases, sizeof cases / sizeof cases[0]);
}
