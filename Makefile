# Build the RISC OS side with an ARMv2 GCC. CMakeLists.txt builds the rest. See
# docs/development.md.
CROSS  ?= $(HOME)/src/armv2-gcc/bin/arm-none-eabi-
CFLAGS  = -std=gnu99 -O2 -Wall -mcpu=arm2 -marm -mno-thumb-interwork \
          -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns \
          -fno-asynchronous-unwind-tables -Iapps/riscos -Iapps/riscos/include \
          -Iinclude -Ilibraries

# Fast.s takes the place of Fast.c.
ENGINE  = $(filter-out %/Fast.c,$(wildcard libraries/StuntCarRacer/Engine/*.c))
HEADERS = $(wildcard include/StuntCarRacer/*.h apps/riscos/*.h \
            apps/riscos/include/*.h libraries/StuntCarRacer/Engine/*.h)
OBJECTS = $(patsubst %.c,build/riscos/%.o,$(notdir $(ENGINE))) \
          build/riscos/host-Main.o build/riscos/host-Sound.o \
          build/riscos/host-Data.o
APP     = build/!StuntCar

all: app build/Spike,ff8 build/SpikeAuto,ff8

app: $(APP)/!RunImage,ff8 $(APP)/!Run,feb $(APP)/!Boot,feb \
    $(APP)/!Help,fff $(APP)/!Sprites,ff9 $(APP)/!Sprites22,ff9 $(APP)/Data,ffd

build:
	mkdir -p $@

build/crt0.o: apps/riscos/crt0.s | build
	$(CROSS)as -mcpu=arm2 -o $@ $<
build/fast.o: apps/riscos/Fast.s | build
	$(CROSS)as -mcpu=arm2 -o $@ $<
build/runtime.o: apps/riscos/runtime.c | build
	$(CROSS)gcc $(CFLAGS) -c -o $@ $<
build/spike.o: apps/riscos/Spike.c apps/riscos/swi.h | build
	$(CROSS)gcc $(CFLAGS) -c -o $@ $<
build/spikeauto.o: apps/riscos/Spike.c apps/riscos/swi.h | build
	$(CROSS)gcc $(CFLAGS) -DAUTOTEST -c -o $@ $<

build/riscos $(APP):
	mkdir -p $@
build/riscos/%.o: libraries/StuntCarRacer/Engine/%.c $(HEADERS) | build/riscos
	$(CROSS)gcc $(CFLAGS) -c -o $@ $<
build/riscos/host-%.o: apps/riscos/%.c $(HEADERS) | build/riscos
	$(CROSS)gcc $(CFLAGS) -c -o $@ $<
build/StuntCar.elf: build/crt0.o $(OBJECTS) build/runtime.o build/fast.o \
    apps/riscos/absolute.ld
	$(CROSS)ld -T apps/riscos/absolute.ld -o $@ $(filter %.o,$^)
$(APP)/!RunImage,ff8: build/StuntCar.elf | $(APP)
	$(CROSS)objcopy -O binary $< '$@'

# The files where most of the time goes.
build/riscos/Maths.o build/riscos/Paint.o build/riscos/Physics.o \
build/riscos/Position.o build/riscos/Scene.o: CFLAGS += -O3

# Time the game and check its pictures: see Tests/Bench.c.
bench: build/Bench,ff8
build/riscos/test-Bench.o: Tests/Bench.c $(HEADERS) | build/riscos
	$(CROSS)gcc $(CFLAGS) -c -o $@ $<
build/Bench.elf: build/crt0.o $(filter-out %/host-Main.o %/host-Sound.o,$(OBJECTS)) \
    build/riscos/test-Bench.o build/runtime.o build/fast.o \
    apps/riscos/absolute.ld
	$(CROSS)ld -T apps/riscos/absolute.ld -o $@ $(filter %.o,$^)
build/Bench,ff8: build/Bench.elf
	$(CROSS)objcopy -O binary $< '$@'

$(APP)/!Run,feb: apps/riscos/!Run | $(APP)
	cp $< '$@'
$(APP)/!Boot,feb: apps/riscos/!Boot | $(APP)
	cp $< '$@'
$(APP)/!Help,fff: apps/riscos/ReadMe | $(APP)
	cp $< '$@'
$(APP)/!Sprites,ff9: tools/icon.py | $(APP)
	python3 $< 12 '$@'
$(APP)/!Sprites22,ff9: tools/icon.py | $(APP)
	python3 $< 20 '$@'
$(APP)/Data,ffd: data/game.decrypted tools/extract.py | $(APP)
	python3 tools/extract.py --trim $< '$@'

# The application to give to others, without the data.
package: build/StuntCar.zip
build/StuntCar.zip: $(APP)/!RunImage,ff8 $(APP)/!Run,feb \
    $(APP)/!Boot,feb $(APP)/!Help,fff $(APP)/!Sprites,ff9 $(APP)/!Sprites22,ff9 \
    apps/riscos/ReadMe LICENSE \
    tools/extract.py tools/package.py
	python3 tools/package.py $@

build/%.elf: build/crt0.o build/%.o build/runtime.o build/fast.o \
    apps/riscos/absolute.ld
	$(CROSS)ld -T apps/riscos/absolute.ld -o $@ $(filter %.o,$^)

build/Spike,ff8: build/spike.elf
	$(CROSS)objcopy -O binary $< '$@'
build/SpikeAuto,ff8: build/spikeauto.elf
	$(CROSS)objcopy -O binary $< '$@'

clean:
	rm -rf build

.PHONY: all app bench clean package
.SECONDARY:
