CONS_BUILD = build/consumidor-tests
CONS_CFLAGS = -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -g -Iinclude

.PHONY: test-consumidor
test-consumidor: $(CONS_BUILD)/test_consumidor mpmc
	$(CONS_BUILD)/test_consumidor
	sh tests/test_mpmc_consumidor.sh ./mpmc

$(CONS_BUILD)/test_consumidor: tests/test_consumidor.c src/consumidor.c src/consumo.c src/msg_mod.c src/shm_mod.c include/consumidor.h include/consumo.h include/msg_mod.h include/common.h
	@mkdir -p $(CONS_BUILD)
	$(CC) $(CONS_CFLAGS) tests/test_consumidor.c src/consumidor.c src/consumo.c src/msg_mod.c src/shm_mod.c -o $@
