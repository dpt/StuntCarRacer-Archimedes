# Build the RISC OS side with an ARMv2 GCC. See README.md.
CROSS  ?= $(HOME)/src/armv2-gcc/bin/arm-none-eabi-
CFLAGS  = -std=gnu99 -O2 -Wall -mcpu=arm2 -marm -mno-thumb-interwork \
          -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns \
          -fno-asynchronous-unwind-tables -Iriscos

all: build/Spike,ff8 build/SpikeAuto,ff8

build:
	mkdir -p $@

build/crt0.o: riscos/crt0.s | build
	$(CROSS)as -mcpu=arm2 -o $@ $<
build/runtime.o: riscos/runtime.c | build
	$(CROSS)gcc $(CFLAGS) -c -o $@ $<
build/spike.o: spike/main.c riscos/swi.h | build
	$(CROSS)gcc $(CFLAGS) -c -o $@ $<
build/spikeauto.o: spike/main.c riscos/swi.h | build
	$(CROSS)gcc $(CFLAGS) -DAUTOTEST -c -o $@ $<

build/%.elf: build/crt0.o build/%.o build/runtime.o riscos/absolute.ld
	$(CROSS)ld -T riscos/absolute.ld -o $@ $(filter %.o,$^)

build/Spike,ff8: build/spike.elf
	$(CROSS)objcopy -O binary $< '$@'
build/SpikeAuto,ff8: build/spikeauto.elf
	$(CROSS)objcopy -O binary $< '$@'

# The Mac host. It needs SDL3.
GAME = $(wildcard src/*.c)
build/stuntcar: sdl/main.c $(GAME) $(wildcard src/*.h) | build
	cc -std=gnu99 -O2 -Wall -Wextra -o $@ sdl/main.c $(GAME) $$(pkg-config --cflags --libs sdl3)

clean:
	rm -rf build

.PHONY: all clean
.SECONDARY:
