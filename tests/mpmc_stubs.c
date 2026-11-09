#include "mpmc_stubs.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/msg.h>
#include <unistd.h>

int __real_msgget(key_t key, int flags);
int __real_msgctl(int queue, int command, struct msqid_ds *info);

static int configured_number(const char *name)
{
    const char *value = getenv(name);
    return value == NULL ? 0 : atoi(value);
}

int __wrap_msgget(key_t key, int flags)
{
    static int calls;
    calls++;
    if (calls == configured_number("MPMC_TEST_FAIL_CREATE")) {
        errno = ENOSPC;
        return -1;
    }
    int queue = __real_msgget(key, flags);
    if (queue >= 0) {
        int ledger = configured_number("MPMC_TEST_LEDGER_FD");
        if (dprintf(ledger, "%d\n", queue) < 0) {
            __real_msgctl(queue, IPC_RMID, NULL);
            _exit(91);
        }
    }
    return queue;
}

int __wrap_msgctl(int queue, int command, struct msqid_ds *info)
{
    static int removals;
    if (command == IPC_RMID) {
        removals++;
        if (removals <= configured_number("MPMC_TEST_FAIL_REMOVE")) {
            errno = EACCES;
            return -1;
        }
    }
    return __real_msgctl(queue, command, info);
}

int produtor_executar(int P, int paradigma, int idx, int n_msgs, int ack)
{
    (void)P;
    (void)paradigma;
    (void)idx;
    (void)n_msgs;
    (void)ack;
    _exit(90);
}

int consumidor_executar(int paradigma, int idx, int n_msgs, int ack)
{
    (void)paradigma;
    (void)idx;
    (void)n_msgs;
    (void)ack;
    _exit(90);
}
