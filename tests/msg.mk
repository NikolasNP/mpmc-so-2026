MSG_BUILD ?= build/msg-tests
MSG_CFLAGS = -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -Werror -g -Iinclude -Itests
MSG_EXTRA_FLAGS ?=
MSG_CLANG ?= clang
MSG_CLANG_TIDY ?= clang-tidy
MSG_PYTHON ?= python3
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

$(MSG_BUILD)/mpmc-test: src/mpmc.c src/shell.c src/msg_mod.c src/shm_mod.c src/consumo.c tests/mpmc_stubs.c tests/mpmc_stubs.h include/msg_mod.h include/shm_mod.h include/consumo.h include/common.h include/shell.h
	@mkdir -p $(MSG_BUILD)
	$(CC) $(MSG_CFLAGS) $(MSG_EXTRA_FLAGS) -include tests/mpmc_stubs.h src/mpmc.c src/shell.c src/msg_mod.c src/shm_mod.c src/consumo.c tests/mpmc_stubs.c -Wl,--wrap=msgget,--wrap=msgctl -o $@
.PHONY: test-msg-all sanitize-msg analyze-msg quality-msg
test-msg-all: test-msg test-msg-integration

sanitize-msg:
	$(MAKE) test-msg-all CC=$(MSG_CLANG) MSG_BUILD=build/msg-sanitize MSG_EXTRA_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer'

analyze-msg:
	@mkdir -p build/msg-tests
	gcc $(MSG_CFLAGS) -fanalyzer -c src/msg_mod.c -o build/msg-tests/msg-analyzed.o

quality-msg: analyze-msg
	MSG_CLANG=$(MSG_CLANG) MSG_CLANG_TIDY=$(MSG_CLANG_TIDY) $(MSG_PYTHON) tests/check_msg_quality.py
