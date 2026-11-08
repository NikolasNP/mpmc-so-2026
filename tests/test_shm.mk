SHM_BUILD ?= build/shm-tests

.PHONY: test-shm
test-shm: $(SHM_BUILD)/test_shm
	$(SHM_BUILD)/test_shm

$(SHM_BUILD)/test_shm: tests/test_shm.c src/shm_mod.c include/shm_mod.h include/common.h
	@mkdir -p $(SHM_BUILD)
	$(CC) $(MSG_CFLAGS) $(MSG_EXTRA_FLAGS) tests/test_shm.c src/shm_mod.c -o $@

.PHONY: sanitize-shm
sanitize-shm:
	$(MAKE) test-shm CC=$(MSG_CLANG) SHM_BUILD=build/shm-sanitize MSG_EXTRA_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer'