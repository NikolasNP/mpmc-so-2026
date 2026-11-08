#include "msg_test.h"

static void creates_private_queues(void)
{
    CHECK(msg_init(3) == 0);
    CHECK(test_queue_count() == 3);
    for (size_t i = 0; i < 3; i++) {
        struct msqid_ds info;
        CHECK(__real_msgctl(test_queue(i), IPC_STAT, &info) == 0);
        CHECK((info.msg_perm.mode & 0777) == 0600);
        CHECK(info.msg_qnum == 0);
        for (size_t j = 0; j < i; j++) CHECK(test_queue(i) != test_queue(j));
    }
}

static void rejects_invalid_count(void)
{
    CHECK_ERROR(msg_init(0), EINVAL);
    CHECK_ERROR(msg_init(-1), EINVAL);
    CHECK(test_queue_count() == 0);
}

static void rejects_reinitialization(void)
{
    CHECK(msg_init(2) == 0);
    CHECK_ERROR(msg_init(1), EALREADY);
    CHECK(test_queue_count() == 2);
    struct msqid_ds info;
    CHECK(__real_msgctl(test_queue(0), IPC_STAT, &info) == 0);
}

static void rolls_back_creation_failure(void)
{
    test_fail_creation(3);
    CHECK_ERROR(msg_init(4), ENOSPC);
    CHECK(test_queue_count() == 2);
    test_assert_removed(test_queue(0));
    test_assert_removed(test_queue(1));
    CHECK(msg_init(1) == 0);
}

static void handles_allocation_failure(void)
{
    test_fail_allocation();
    CHECK_ERROR(msg_init(2), ENOMEM);
    CHECK(test_queue_count() == 0);
    CHECK(msg_init(1) == 0);
}

int main(void)
{
    const test_case cases[] = {
        { "cria filas distintas com permissao 0600", creates_private_queues },
        { "rejeita quantidade invalida", rejects_invalid_count },
        { "rejeita inicializacao repetida", rejects_reinitialization },
        { "reverte criacao parcial e permite tentar novamente", rolls_back_creation_failure },
        { "trata falha de alocacao sem criar filas", handles_allocation_failure }
    };
    return test_run(cases, sizeof cases / sizeof cases[0]);
}
