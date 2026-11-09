CC     = gcc
CFLAGS = -Wall -Wextra -g -Iinclude
SRC    = $(wildcard src/*.c)
OBJ    = $(SRC:src/%.c=build/%.o)

mpmc: $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^

build/%.o: src/%.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build:
	mkdir -p build

clean:
	rm -rf build mpmc

include tests/msg.mk
include tests/test_shm.mk
include tests/consumidor.mk
