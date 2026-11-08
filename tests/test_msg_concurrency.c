#include "msg_test.h"
#include <unistd.h>

enum { WRITERS = 2, READERS = 4, PER_WRITER = 512, TOTAL = 1024 };

static void consume_to_pipe(int output)
{
    for (int i = 0; i < TOTAL / READERS; i++) {
        mensagem_t received;
        CHECK(msg_receive(1, &received, MSG_BLOQUEANTE) == 0);
        CHECK(write(output, &received, sizeof received) == sizeof received);
    }
    _exit(0);
}

static void produce_batch(void)
{
    for (int i = 1; i <= PER_WRITER; i++) {
        mensagem_t message = test_message(i);
        CHECK(msg_send(1, &message, MSG_BLOQUEANTE) == 0);
    }
    _exit(0);
}

static mensagem_t read_message(int input)
{
    mensagem_t message;
    unsigned char *destination = (unsigned char *)&message;
    size_t total = 0;
    while (total < sizeof message) {
        ssize_t size = read(input, destination + total, sizeof message - total);
        CHECK(size > 0);
        total += (size_t)size;
    }
    return message;
}

static void transfers_without_loss_or_duplicates(void)
{
    CHECK(msg_init(1) == 0);
    int output[2];
    CHECK(pipe(output) == 0);
    pid_t readers[READERS], writers[WRITERS];
    for (int i = 0; i < READERS; i++) {
        readers[i] = fork();
        CHECK(readers[i] >= 0);
        if (readers[i] == 0) {
            close(output[0]);
            consume_to_pipe(output[1]);
        }
    }
    for (int i = 0; i < WRITERS; i++) {
        writers[i] = fork();
        CHECK(writers[i] >= 0);
        if (writers[i] == 0) {
            close(output[0]);
            close(output[1]);
            produce_batch();
        }
    }
    close(output[1]);
    int seen[WRITERS][PER_WRITER] = {{0}};
    for (int i = 0; i < TOTAL; i++) {
        mensagem_t message = read_message(output[0]);
        int writer = -1;
        for (int j = 0; j < WRITERS; j++) {
            if (message.pid == writers[j]) writer = j;
        }
        CHECK(writer >= 0);
        CHECK(message.seq >= 1 && message.seq <= PER_WRITER);
        CHECK(seen[writer][message.seq - 1]++ == 0);
        CHECK(message.envio.tv_sec == 100);
        CHECK(message.envio.tv_nsec == 123456789);
    }
    close(output[0]);
    for (int i = 0; i < WRITERS; i++) test_wait_success(writers[i]);
    for (int i = 0; i < READERS; i++) test_wait_success(readers[i]);
    mensagem_t received;
    CHECK_ERROR(msg_receive(1, &received, MSG_NAO_BLOQUEANTE), ENOMSG);
    CHECK(msg_destroy() == 0);
}

int main(void)
{
    const test_case cases[] = {
        { "1024 mensagens, dois emissores e quatro receptores sem perda ou duplicacao",
          transfers_without_loss_or_duplicates }
    };
    return test_run(cases, sizeof cases / sizeof cases[0]);
}
