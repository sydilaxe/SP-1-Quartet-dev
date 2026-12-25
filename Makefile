# Quartet
#   make test       the engine on the host: checks, and WAVs in build/test
#   make firmware   quartet.bin (needs ZEPHYR_BASE and the Zephyr SDK; see README)
#   make bench      Cortex-M4 cycle estimate (needs the SDK's gcc, pip install unicorn capstone)
CC ?= cc
CFLAGS := -O2 -std=gnu11 -Wall -Wextra -fno-math-errno -ffp-contract=off

test: build/west_test build/link_test build/keep_test
	mkdir -p build/test
	./build/link_test
	./build/keep_test
	./build/west_test build/test

build/link_test: test/link_test.c link/link.c link/link.h engine/west.c engine/west.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iengine -Ilink -o $@ test/link_test.c link/link.c engine/west.c -lm

build/west_test: test/west_test.c engine/west.c engine/west.h
	mkdir -p build
	$(CC) $(CFLAGS) -Wno-misleading-indentation -Iengine -o $@ test/west_test.c engine/west.c -lm

build/keep_test: test/keep_test.c firmware/src/keep.c firmware/src/keep.h engine/west.c engine/west.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iengine -Ifirmware/src -o $@ test/keep_test.c firmware/src/keep.c engine/west.c -lm

firmware:
	./scripts/build-firmware.sh

bench:
	python3 tools/bench_m4.py -v

.PHONY: test firmware bench
