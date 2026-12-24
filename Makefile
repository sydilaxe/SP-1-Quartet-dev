# SP-1West
#   make test       the engine on the host: checks, and WAVs in build/test
#   make firmware   sp1west.bin (needs ZEPHYR_BASE and the Zephyr SDK; see README)
#   make bench      Cortex-M4 cycle estimate (needs the SDK's gcc, pip install unicorn capstone)
CC ?= cc
CFLAGS := -O2 -std=gnu11 -Wall -Wextra -fno-math-errno -ffp-contract=off

test: build/west_test
	mkdir -p build/test
	./build/west_test build/test

build/west_test: test/west_test.c engine/west.c engine/west.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iengine -o $@ test/west_test.c engine/west.c -lm

firmware:
	./scripts/build-firmware.sh

bench:
	python3 tools/bench_m4.py -v

.PHONY: test firmware bench
