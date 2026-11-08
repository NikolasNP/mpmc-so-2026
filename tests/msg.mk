MSG_BUILD ?= build/msg-tests
MSG_CFLAGS = -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -Werror -g -Iinclude -Itests
MSG_EXTRA_FLAGS ?=
MSG_WRAP = -Wl,--wrap=msgget,--wrap=msgctl,--wrap=msgsnd,--wrap=msgrcv,--wrap=calloc
MSG_TEST_SOURCES = $(wildcard tests/test_msg_*.c)
MSG_TEST_BINS = $(patsubst tests/%.c,$(MSG_BUILD)/%,$(MSG_TEST_SOURCES))

.PHONY: test-msg
test-msg: $(MSG_TEST_BINS)
	@set -e; for test in $(MSG_TEST_BINS); do "$$test"; done

$(MSG_BUILD)/test_msg_%: tests/test_msg_%.c tests/msg_test.c src/msg_mod.c tests/msg_test.h include/msg_mod.h include/common.h
	@mkdir -p $(MSG_BUILD)
	$(CC) $(MSG_CFLAGS) $(MSG_EXTRA_FLAGS) $< tests/msg_test.c src/msg_mod.c $(MSG_WRAP) -o $@

.PHONY: test-msg-integration
test-msg-integration: $(MSG_BUILD)/mpmc-test
	MPMC_TEST_BINARY=$(MSG_BUILD)/mpmc-test python3 tests/test_mpmc_msg.py

$(MSG_BUILD)/mpmc-test: src/mpmc.c src/shell.c src/msg_mod.c tests/mpmc_stubs.c tests/mpmc_stubs.h include/msg_mod.h include/common.h include/shell.h
	@mkdir -p $(MSG_BUILD)
	$(CC) $(MSG_CFLAGS) $(MSG_EXTRA_FLAGS) -include tests/mpmc_stubs.h src/mpmc.c src/shell.c src/msg_mod.c tests/mpmc_stubs.c -Wl,--wrap=msgget,--wrap=msgctl -o $@
