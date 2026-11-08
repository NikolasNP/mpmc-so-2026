#include "msg_test.h"
#include <unistd.h>

static void removes_all_and_reinitializes(void)
{
    CHECK(msg_destroy() == 0);
    CHECK(msg_init(3) == 0);
    CHECK(msg_destroy() == 0);
    for (size_t i = 0; i < 3; i++) test_assert_removed(test_queue(i));
    CHECK(msg_destroy() == 0);
    CHECK(msg_init(1) == 0);
    CHECK(msg_destroy() == 0);
    test_assert_removed(test_queue(3));
}

static void refuses_child_cleanup(void)
{
    CHECK(msg_init(1) == 0);
    pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        CHECK_ERROR(msg_destroy(), EPERM);
        _exit(0);
    }
    test_wait_success(child);
    struct msqid_ds info;
    CHECK(__real_msgctl(test_queue(0), IPC_STAT, &info) == 0);
    CHECK(msg_destroy() == 0);
}

static void accepts_external_removal(void)
{
    CHECK(msg_init(2) == 0);
    CHECK(__real_msgctl(test_queue(0), IPC_RMID, NULL) == 0);
    CHECK(msg_destroy() == 0);
    test_assert_removed(test_queue(1));
}

static void retries_failed_cleanup(void)
{
    CHECK(msg_init(3) == 0);
    test_fail_removal(test_queue(1), 1);
    CHECK_ERROR(msg_destroy(), EACCES);
    test_assert_removed(test_queue(0));
    test_assert_removed(test_queue(2));
    CHECK_ERROR(msg_init(1), EALREADY);
    CHECK(msg_destroy() == 0);
    test_assert_removed(test_queue(1));
    CHECK(msg_init(1) == 0);
    CHECK(msg_destroy() == 0);
}

static void retries_failed_rollback(void)
{
    /* Obtem um ID para configurar a injeção antes da criação seguinte. */
    CHECK(msg_init(1) == 0);
    CHECK(msg_destroy() == 0);
    /* O wrapper conhece a primeira fila criada nesta tentativa por modo -2. */
    test_fail_removal(-2, 1);
    test_fail_creation(4);
    CHECK_ERROR(msg_init(3), ENOSPC);
    test_assert_removed(test_queue(2));
    CHECK_ERROR(msg_init(1), EALREADY);
    CHECK(msg_destroy() == 0);
    test_assert_removed(test_queue(1));
}

int main(void)
{
    const test_case cases[] = {
        { "remove todas, aceita repeticao e reinicializa", removes_all_and_reinitializes },
        { "impede destruicao pelos filhos", refuses_child_cleanup },
        { "aceita fila removida externamente", accepts_external_removal },
        { "continua limpeza e permite repetir falha", retries_failed_cleanup },
        { "preserva erro de criacao e permite repetir rollback", retries_failed_rollback }
    };
    return test_run(cases, sizeof cases / sizeof cases[0]);
}
