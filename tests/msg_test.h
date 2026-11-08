#ifndef MSG_TEST_H
#define MSG_TEST_H

#include <errno.h>
#include <stddef.h>
#include <sys/msg.h>
#include <sys/types.h>
#include "msg_mod.h"

typedef void (*test_fn)(void);
typedef struct {
    const char *name;
    test_fn run;
} test_case;

void test_fail(const char *expression, const char *file, int line);
#define CHECK(expression) do { \
    if (!(expression)) test_fail(#expression, __FILE__, __LINE__); \
} while (0)
#define CHECK_ERROR(expression, expected) do { \
    errno = 0; \
    CHECK((expression) == -1); \
    CHECK(errno == (expected)); \
} while (0)

int test_run(const test_case *cases, size_t count);
int test_queue(size_t index);
size_t test_queue_count(void);
void test_fail_creation(int call);
void test_fail_removal(int queue, int attempts);
void test_fail_allocation(void);
void test_assert_removed(int queue);
void test_wait_success(pid_t child);
void test_set_ready_fd(int fd);
void test_read_ready(int fd);
void test_assert_waiting(int fd);
void test_fill_queue(int queue);
void test_start_interrupts(void);
void test_stop_interrupts(void);
mensagem_t test_message(int sequence);
void test_equal_message(const mensagem_t *actual, const mensagem_t *expected);

int __real_msgget(key_t key, int flags);
int __real_msgctl(int queue, int command, struct msqid_ds *info);
int __real_msgsnd(int queue, const void *message, size_t size, int flags);
ssize_t __real_msgrcv(int queue, void *message, size_t size, long type, int flags);
void *__real_calloc(size_t count, size_t size);

#endif
