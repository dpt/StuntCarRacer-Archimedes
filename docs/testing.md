# Testing

## The original as a reference

The port is checked against the original program, which runs under the Musashi 68000 emulator. Put these in `data/`, which git ignores:

- `StuntCarRacer.slave`, from the Framerate Unleashed 1.1 PAL release. It contains the assembled game.
- `game.decrypted`, made with `tools/extract.py DISK data/game.decrypted`. The release's `Disk.1` works.

Then:

    ref/build.sh
    build/dis data/StuntCarRacer.slave > build/dis.txt
    git -C ../stuntcarracer show aac267a:StuntCarRacer.s > build/StuntCarRacer-1.1.s
    python3 ref/symbols.py build/StuntCarRacer-1.1.s build/dis.txt > build/symbols.txt
    Tests/run.sh

`symbols.py` matches every source instruction with the slave, so it also proves that the two agree. Commit `aac267a` is version 1.1; later source adds Enhanced Graphics.

`build/ref` plays a script of joystick and key presses and saves screenshots or memory. `ref/scenarios.py` writes ten such scripts. `ref/layout.txt` lists every data block and how the program used it in those runs; "unused" means only that these runs did not reach it.

## The tests

`Tests/run.sh` also needs the recorded races: `ref/scenarios.py` writes the scripts to `build/scripts`, and `build/ref` saves each run in `build/runs/NAME`. `Tests/Races.c` runs the C version beside the original in nine races, then from 160,000 randomly changed states, and compares all of the game's memory, apart from a short list of scratch variables, and every pixel of the view and of the car in front of it. `Tests/Screens.c` and `Tests/League.c` do the same for the pages and the rules of the league, and `Tests/Menu.c` plays seasons, saves and loads without the original. `Tests/one.sh STEPS FILE...` is a quicker version for some of the files.

## The benchmark

`make bench` builds `build/Bench,ff8`, which drives and draws a fixed race on each of the eight tracks. It needs `StuntCar$Dir` set to a directory with `Data` in it and an 800K slot, and it writes a checksum of the pictures and the time of each track, in hex centiseconds, to `BenchOut` there. Built for the computer you work on, it prints the same checksums:

    cc -O2 -Iinclude -Ilibraries Tests/Bench.c libraries/StuntCarRacer/Engine/*.c -o build/test-bench
    build/test-bench

Results on Arculator, in pictures a second over all eight tracks. Every checksum matched the Mac's.

| Machine | Pictures/s |
|---|---|
| A3000, 8 MHz ARM2 | 24.3 |
| A5000, 25 MHz ARM3, cache off | 37.9 |
| A5000, 25 MHz ARM3 | 55.9 |
| A540, 26 MHz ARM3 | 56.7 |
| A5000 with a 35 MHz ARM3 | 63.2 |

The benchmark does not wait for the display, so it can pass 50.
