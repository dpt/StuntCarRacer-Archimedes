# Build the RISC OS side with an ARMv2 GCC. CMakeLists.txt builds the rest. See
# README.md.
CROSS  ?= $(HOME)/src/armv2-gcc/bin/arm-none-eabi-
CFLAGS  = -std=gnu99 -O2 -Wall -mcpu=arm2 -marm -mno-thumb-interwork \
          -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns \
          -fno-asynchronous-unwind-tables -Iapps/riscos

all: build/Spike,ff8 build/SpikeAuto,ff8

build:
	mkdir -p $@

build/crt0.o: apps/riscos/crt0.s | build
	$(CROSS)as -mcpu=arm2 -o $@ $<
build/runtime.o: apps/riscos/runtime.c | build
	$(CROSS)gcc $(CFLAGS) -c -o $@ $<
build/spike.o: apps/riscos/Spike.c apps/riscos/swi.h | build
	$(CROSS)gcc $(CFLAGS) -c -o $@ $<
build/spikeauto.o: apps/riscos/Spike.c apps/riscos/swi.h | build
	$(CROSS)gcc $(CFLAGS) -DAUTOTEST -c -o $@ $<

build/%.elf: build/crt0.o build/%.o build/runtime.o apps/riscos/absolute.ld
	$(CROSS)ld -T apps/riscos/absolute.ld -o $@ $(filter %.o,$^)

build/Spike,ff8: build/spike.elf
	$(CROSS)objcopy -O binary $< '$@'
build/SpikeAuto,ff8: build/spikeauto.elf
	$(CROSS)objcopy -O binary $< '$@'

clean:
	rm -rf build

.PHONY: all clean
.SECONDARY:
