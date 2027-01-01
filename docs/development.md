# Development

## The code

`libraries/StuntCarRacer/Engine/` is the game, without any part of a machine. `include/StuntCarRacer/StuntCarRacer.h` is what a host uses. `apps/` holds the hosts and `Tests/` the comparisons with the original.

`scrstate_t`, in `State.h`, holds everything that belongs to one game, and each routine takes a pointer to it, so several games can run in one program. They share the original's data and the tables made from it, which do not change. A host calls `scr_create()` for each game and supplies `scr_play_sample()`.

The code follows the standards of the sibling ChaseHQ C port. Where a routine is a translation, the title of its comment starts with the original's name for it. `cmake --build build/cmake --target format` lays the code out with clang-format and checks the comments against the routines. `State.h` is laid out by hand.

`Engine/Fast.c` holds the inner loops. `apps/riscos/Fast.s` takes its place on the Archimedes, so a change to one needs the same change to the other.

## Building for the Archimedes

`tools/build-toolchain.sh WORKDIR` builds an ARMv2 GCC into `~/src/armv2-gcc`. Then run `make`, which builds the game and [the spike](#the-spike).

We use GCC 8.5 because later releases dropped ARMv2. The program links no C library: `apps/riscos/` holds the start-up code, SWI calls, division and the few library routines that the game uses.

We do not use [ArchieSDK](https://gitlab.com/_targz/archiesdk). It has the same compiler, its memory routines are slower than ours, and in January 2027 its `memcmp` and `memmove` gave wrong results.

`make` builds `build/!StuntCar`, a RISC OS application. It puts the parts of `data/game.decrypted` that the game reads into the application's `Data` file, so do not give the result to others. `make package` builds `build/StuntCar.zip` to give away instead: the application without `Data`, `tools/extract.py` to make that file from a disk image, and `apps/riscos/ReadMe`, which explains how. The application has the same text as its `!Help`. Unpack the zip file on RISC OS, so that the files keep their types. The list of parts is in `tools/extract.py`; if the game starts to read something new, add it there.

## Releases

GitHub Actions checks each push to `main` and each pull request: it builds the Mac program and the Archimedes package, and keeps `StuntCar.zip` with the run. It cannot run the comparisons with the original or the benchmark, which need the game's data. So to make a release, run `Tests/run.sh` first, then push a tag:

    git tag v1.0
    git push origin v1.0

That makes a draft release with `StuntCar.zip`. Try the package, then publish the draft on GitHub.

## Tools

- `tools/extract.py`: decrypts the game program and the title picture from a disk image. `--trim` makes the Archimedes data file and `--selftest` checks the script.
- `tools/icon.py`: makes the application's icons from the drawings inside it.
- `tools/package.py`: makes the zip file, with RISC OS file types.
- `tools/arculator-script.patch`: adds scripted key presses to Arculator. It applies on top of StuntRacer2000's `arculator-dump.patch`.
- `tools/arcscript.py`: writes those scripts.
- `tools/layout.py`: makes `ref/layout.txt` from recorded runs.
- `tools/sheet.py`: joins screenshots into one image.
- `tools/screen.py`: turns dumped screen memory into a PNG.

## The spike

`build/Spike,ff8` shows a moving bar in MODE 9 with two screen banks. Z and X steer, Escape quits. It saves its measurements as `SpikeOut`. `SpikeAuto` stops after 250 frames.

Results on Arculator (A3000, ARM2, RISC OS 3.10, 2 MB):

- 250 frames in 4.99 seconds, so a steady 50 Hz while redrawing the whole screen
- about 6.8 ms to fill one 320x256 screen from C
- Z, X and Escape all detected
