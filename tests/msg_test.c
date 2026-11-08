#include "msg_test.h"

#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#define TEST_MAX_QUEUES 256
#define TEST_TIMEOUT_MS 10000

/* Instrumentação pertence somente ao executável de testes. O supervisor
 * recebe todos os IDs criados e limpa recursos mesmo se o caso abortar. */
static struct {
    int ledger_fd;
    int ready_fd;
    int queues[TEST_MAX_QUEUES];
    size_t count;
    int create_calls;
    int fail_create;
    int remove_queue;
    int remove_attempts;
    int fail_allocate;
} fixture = { .ledger_fd = -1, .ready_fd = -1, .remove_queue = -1 };

void test_fail(const char *expression, const char *file, int line)
{
    fprintf(stderr, "%s:%d: %s (errno=%d)\n", file, line, expression, errno);
    _exit(EXIT_FAILURE);
}

int __wrap_msgget(key_t key, int flags)
{
    fixture.create_calls++;
    if (fixture.create_calls == fixture.fail_create) {
        errno = ENOSPC;
        return -1;
    }
    int queue = __real_msgget(key, flags);
    if (queue >= 0) {
        CHECK(fixture.count < TEST_MAX_QUEUES);
        fixture.queues[fixture.count++] = queue;
        CHECK(write(fixture.ledger_fd, &queue, sizeof queue) == sizeof queue);
    }
    return queue;
}

int __wrap_msgctl(int queue, int command, struct msqid_ds *info)
{
    if (command == IPC_RMID && fixture.remove_queue == -2) {
        fixture.remove_queue = queue;
    }
    if (command == IPC_RMID && queue == fixture.remove_queue &&
        fixture.remove_attempts > 0) {
        fixture.remove_attempts--;
        errno = EACCES;
        return -1;
    }
    return __real_msgctl(queue, command, info);
}

void *__wrap_calloc(size_t count, size_t size)
{
    if (fixture.fail_allocate) {
        fixture.fail_allocate = 0;
        errno = ENOMEM;
        return NULL;
    }
    return __real_calloc(count, size);
}

static void notify_operation(void)
{
    if (fixture.ready_fd >= 0) {
        const char ready = 'R';
        CHECK(write(fixture.ready_fd, &ready, 1) == 1);
        fixture.ready_fd = -1;
    }
}

int __wrap_msgsnd(int queue, const void *message, size_t size, int flags)
{
    notify_operation();
    return __real_msgsnd(queue, message, size, flags);
}

ssize_t __wrap_msgrcv(int queue, void *message, size_t size, long type, int flags)
{
    notify_operation();
    return __real_msgrcv(queue, message, size, type, flags);
}

int test_queue(size_t index)
{
    CHECK(index < fixture.count);
    return fixture.queues[index];
}

size_t test_queue_count(void) { return fixture.count; }
void test_fail_creation(int call) { fixture.fail_create = call; }
void test_fail_allocation(void) { fixture.fail_allocate = 1; }
void test_set_ready_fd(int fd) { fixture.ready_fd = fd; }

void test_fail_removal(int queue, int attempts)
{
    fixture.remove_queue = queue;
    fixture.remove_attempts = attempts;
}

void test_assert_removed(int queue)
{
    struct msqid_ds info;
    CHECK(__real_msgctl(queue, IPC_STAT, &info) == -1);
    CHECK(errno == EINVAL || errno == EIDRM);
}

void test_wait_success(pid_t child)
{
    int status;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status));
    CHECK(WEXITSTATUS(status) == 0);
}

void test_read_ready(int fd)
{
    char ready;
    CHECK(read(fd, &ready, 1) == 1);
    CHECK(ready == 'R');
}

void test_assert_waiting(int fd)
{
    struct pollfd event = { .fd = fd, .events = POLLIN };
    /* Janela de observação de ausência de conclusão, sem sleep. */
    CHECK(poll(&event, 1, 50) == 0);
}

void test_fill_queue(int queue)
{
    struct msqid_ds info;
    CHECK(__real_msgctl(queue, IPC_STAT, &info) == 0);
    info.msg_qbytes = sizeof(mensagem_t);
    CHECK(__real_msgctl(queue, IPC_SET, &info) == 0);
    msg_ipc_t message = { .mtype = 1, .dado = test_message(1) };
    CHECK(__real_msgsnd(queue, &message, sizeof message.dado, 0) == 0);
}

static void handle_interrupt(int signal_number)
{
    (void)signal_number;
}

void test_start_interrupts(void)
{
    struct sigaction action = {0};
    action.sa_handler = handle_interrupt;
    sigemptyset(&action.sa_mask);
    CHECK(sigaction(SIGALRM, &action, NULL) == 0);
    /* O sinal repetido é o estímulo do teste; não depende de acertar a
     * janela entre a notificação por pipe e a entrada na chamada bloqueante. */
    struct itimerval timer = {
        .it_interval = { .tv_usec = 20000 },
        .it_value = { .tv_usec = 20000 }
    };
    CHECK(setitimer(ITIMER_REAL, &timer, NULL) == 0);
}

void test_stop_interrupts(void)
{
    struct itimerval timer = {0};
    CHECK(setitimer(ITIMER_REAL, &timer, NULL) == 0);
}

mensagem_t test_message(int sequence)
{
    mensagem_t message = { .pid = getpid(), .seq = sequence,
                          .envio = { .tv_sec = 100, .tv_nsec = 123456789 } };
    return message;
}

void test_equal_message(const mensagem_t *actual, const mensagem_t *expected)
{
    CHECK(actual->pid == expected->pid);
    CHECK(actual->seq == expected->seq);
    CHECK(actual->envio.tv_sec == expected->envio.tv_sec);
    CHECK(actual->envio.tv_nsec == expected->envio.tv_nsec);
}

static long milliseconds(void)
{
    struct timespec now;
    CHECK(clock_gettime(CLOCK_MONOTONIC, &now) == 0);
    return now.tv_sec * 1000L + now.tv_nsec / 1000000L;
}

static int collect_queues(int fd, int *queues, size_t *count)
{
    long deadline = milliseconds() + TEST_TIMEOUT_MS;
    struct pollfd event = { .fd = fd, .events = POLLIN };
    while (*count < TEST_MAX_QUEUES) {
        long remaining = deadline - milliseconds();
        if (remaining <= 0) return -1;
        int ready = poll(&event, 1, (int)remaining);
        if (ready < 0 && errno == EINTR) continue;
        if (ready <= 0) return -1;
        ssize_t size = read(fd, &queues[*count], sizeof queues[0]);
        if (size == 0) return 0;
        if (size != sizeof queues[0]) return -1;
        (*count)++;
    }
    return -1;
}

static int run_case(const test_case *test)
{
    int ledger[2];
    CHECK(pipe(ledger) == 0);
    fflush(NULL);
    pid_t worker = fork();
    CHECK(worker >= 0);
    if (worker == 0) {
        CHECK(setpgid(0, 0) == 0);
        close(ledger[0]);
        fixture.ledger_fd = ledger[1];
        test->run();
        _exit(EXIT_SUCCESS);
    }
    close(ledger[1]);
    int queues[TEST_MAX_QUEUES];
    size_t count = 0;
    int collected = collect_queues(ledger[0], queues, &count);
    close(ledger[0]);
    if (collected < 0) kill(-worker, SIGKILL);
    int status;
    CHECK(waitpid(worker, &status, 0) == worker);
    kill(-worker, SIGKILL);
    for (size_t i = 0; i < count; i++) {
        int result = __real_msgctl(queues[i], IPC_RMID, NULL);
        CHECK(result == 0 || errno == EINVAL || errno == EIDRM);
    }
    int passed = collected == 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    printf("%s %s\n", passed ? "PASS" : "FAIL", test->name);
    return passed ? 0 : 1;
}

int test_run(const test_case *cases, size_t count)
{
    int failures = 0;
    for (size_t i = 0; i < count; i++) failures += run_case(&cases[i]);
    printf("%zu testes; %d falhas\n", count, failures);
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
