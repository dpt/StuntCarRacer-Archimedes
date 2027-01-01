# Stunt Car Racer for the Acorn Archimedes

A port of the Amiga game (Geoff Crammond / MicroStyle, 1989) to the Archimedes, translated from the disassembly in the sibling `stuntcarracer` repo. Target: 8 MHz ARM2, RISC OS 3.1, 2 MB.

**No game data is included.** You need your own PAL disk image.

## Status

- Toolchain and hardware spike: working on an emulated A3000.
- Data extraction: works with the original PAL disk. The Quartex route is tested only with a synthetic disk.
- 68000 reference: runs the original game on the Mac, including all eight tracks and a league race.
- Game code: maths, random numbers, track loading, the player's controls, car physics and position on the track, the engine's pitch, the opponent, collisions between the cars, damage, lap times and the end of a race are translated and match the original.
- Drawing: the view of the road and everything in front of it (dust, sparks, the car, wheels, flames, chains and messages) match the original pixel for pixel. The strips of tyre that the Amiga shows as hardware sprites are only checked by eye. The dashboard's instruments and the track preview match too, except that the port shows the icons for who leads and who won the last lap, which version 1.1 draws where they are never seen.
- Whole races: the port's own main loop matches the original's in every picture, on all eight tracks.
- Front end: the menus, the league for one to eight players, the results, the hall of fame and the files. Each page matches the original pixel for pixel, except the two pages about files, and so do the league's rules. Left out: the link to another computer, the index of 30 games on a disc, the moment in which a chosen line changes colour and the hidden key that skips a race.
- Archimedes program: plays the whole game, with sound, on an emulated 8 MHz ARM2 with 2 MB. It draws about 23 pictures a second in a short practice race, from about 17 to 25 depending on the view. A whole league season, given up race by race, was played, saved and loaded again there. The joystick is not tested, and nothing has run on real hardware.
- ARM3: the same program runs on an emulated A5000 (25 MHz ARM3, RISC OS 3.10, 2 MB). A short practice race drew 50 pictures a second, the most that the display allows, and 39 in the heaviest view. The game itself runs at the same speed as on the ARM2. The league, saving and loading are not tested there.
- Mac program: plays the whole game, with sound.

## The code

`libraries/StuntCarRacer/Engine/` is the game, without any part of a machine. `include/StuntCarRacer/StuntCarRacer.h` is what a host uses. `apps/` holds the hosts and `Tests/` the comparisons with the original.

`scrstate_t`, in `State.h`, holds everything that belongs to one game, and each routine takes a pointer to it, so several games can run in one program. They share the original's data and the tables made from it, which do not change. A host calls `scr_create()` for each game and supplies `scr_play_sample()`.

The code follows the standards of the sibling ChaseHQ C port. Where a routine is a translation, the title of its comment starts with the original's name for it. `cmake --build build/cmake --target format` lays the code out with clang-format and checks the comments against the routines. `State.h` is laid out by hand.

## Playing on the Mac

`apps/sdl3/Main.c` is a small host that needs SDL3 and `data/game.decrypted`.

    cmake -S . -B build/cmake
    cmake --build build/cmake
    build/cmake/StuntCarRacer

In the menus, up and down or the digits choose a line, and space or Return accepts it. Before a race, left and right turn the track and space starts. In a race the arrow keys drive, space is boost and P pauses. Escape gives up, which loses a league race. Close the window to leave.

Saved leagues and the track records are files in `~/Library/Application Support/StuntCarRacer/`.

## Playing on the Archimedes

`make` builds `build/!StuntCar`, a RISC OS application. It puts the parts of `data/game.decrypted` that the game reads into the application's `Data` file, so do not give the result to others. `make package` builds `build/StuntCar.zip` to give away instead: the application without `Data`, `tools/extract.py` to make that file from a disk image, and `apps/riscos/ReadMe`, which explains how. The application has the same text as its `!Help`. Unpack it on RISC OS, so that the files keep their types. The list of parts is in `tools/extract.py`; if the game starts to read something new, add it there. The program needs 672K of memory and 80K of screen memory, which it claims for itself if it can.

The keys are those of the Mac version, with the cursor keys as arrows. Shift and Escape together leave the program from a menu. A joystick works too, if its driver provides `Joystick_Read`.

Inside the application, `Leagues` holds saved leagues and `Records` the track records.

## The reference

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

`Tests/run.sh` also needs the recorded races: `ref/scenarios.py` writes the scripts to `build/scripts`, and `build/ref` saves each run in `build/runs/NAME`. `Tests/Races.c` runs the C version beside the original in nine races, then from 160,000 randomly changed states, and compares all of the game's memory, apart from a short list of scratch variables, and every pixel of the view and of the car in front of it. `Tests/Screens.c` and `Tests/League.c` do the same for the pages and the rules of the league, and `Tests/Menu.c` plays seasons, saves and loads without the original. `Tests/one.sh STEPS FILE...` is a quicker version for some of the files.

`Engine/Fast.c` holds the inner loops. `apps/riscos/Fast.s` takes its place on the Archimedes, so a change to one needs the same change to the other. `make bench` builds `build/Bench,ff8`, which drives and draws a fixed race on each of the eight tracks. It needs `StuntCar$Dir` set to a directory with `Data` in it and an 800K slot, and it writes a checksum of the pictures and the time of each track, in hex centiseconds, to `BenchOut` there. Built for the computer you work on, it prints the same checksums:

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

`build/ref` plays a script of joystick and key presses and saves screenshots or memory. `ref/scenarios.py` writes ten such scripts. `ref/layout.txt` lists every data block and how the program used it in those runs; "unused" means only that these runs did not reach it.

## Building

`tools/build-toolchain.sh WORKDIR` builds an ARMv2 GCC into `~/src/armv2-gcc`. Then run `make`, which builds the game and the spike below.

We use GCC 8.5 because later releases dropped ARMv2. The program links no C library: `apps/riscos/` holds the start-up code, SWI calls, division and the few library routines that the game uses.

## Releases

GitHub Actions checks each push to `main` and each pull request: it builds the Mac program and the Archimedes package, and keeps `StuntCar.zip` with the run. It cannot run the comparisons with the original or the benchmark, which need the game's data. So to make a release, run `Tests/run.sh` first, then push a tag:

    git tag v1.0
    git push origin v1.0

That makes a draft release with `StuntCar.zip`. Try the package, then publish the draft on GitHub.

## The spike

`build/Spike,ff8` shows a moving bar in MODE 9 with two screen banks. Z and X steer, Escape quits. It saves its measurements as `SpikeOut`. `SpikeAuto` stops after 250 frames.

Results on Arculator (A3000, ARM2, RISC OS 3.10, 2 MB):

- 250 frames in 4.99 seconds, so a steady 50 Hz while redrawing the whole screen
- about 6.8 ms to fill one 320x256 screen from C
- Z, X and Escape all detected

## Tools

- `tools/extract.py`: decrypts the game program from a disk image. `--trim` makes the Archimedes data file and `--selftest` checks the script.
- `tools/icon.py`: makes the application's icons from the drawings inside it.
- `tools/package.py`: makes the zip file, with RISC OS file types.
- `tools/arculator-script.patch`: adds scripted key presses to Arculator. It applies on top of StuntRacer2000's `arculator-dump.patch`.
- `tools/arcscript.py`: writes those scripts.
- `tools/layout.py`: makes `ref/layout.txt` from recorded runs.
- `tools/sheet.py`: joins screenshots into one image.
- `tools/screen.py`: turns dumped screen memory into a PNG.

## Licence

The port's code is released under the MIT licence; see `LICENSE`. The original game, its data and its design are not covered and remain the property of their owners.
