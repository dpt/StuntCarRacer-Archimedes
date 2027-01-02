# Stunt Car Racer for the Acorn Archimedes

![The view from the driver's seat: the other car climbs a ramp ahead](docs/race.png)

A port of the Amiga game Stunt Car Racer (Geoff Crammond / MicroStyle, 1989) to the Archimedes, in portable C with ARM assembler for the critical inner loops. It is translated from [this disassembly and adaptation of the original](https://github.com/Vesuri/stuntcarracer) and checked against it, picture by picture. A small SDL host plays the same game anywhere SDL3 runs.

The whole game works, with sound, menus and the league, on an emulated 8 MHz ARM2 with RISC OS 3.1 and 1 MB. It draws about 23 pictures a second there, and up to 50 on an ARM3. I have not yet run it on real hardware. The link to another computer is left out. See [docs/status.md](docs/status.md).

## The game's data

**No game data is included.** You need your own image of the PAL edition disk, and Python 3. Extract it like so:

    mkdir -p data
    python3 tools/extract.py DISK.adf data/game.decrypted

(A file made with version 1.0 of this project still works, but has no title picture. Run it again to extract the title picture.) 

The extracted data is copyright, so do not give it to others, nor an application that contains it.

## Playing on the Archimedes

Note: We build our own GCC here. Build the ARMv2 compiler once, on desktop, then the application:

    tools/build-toolchain.sh WORKDIR
    make

Copy `build/!StuntCar` to the Archimedes, keeping the file types, and run it. It needs 688K of memory, and 80K of screen memory, which it claims for itself if it can.

`make package` builds `build/StuntCar.zip`, which has no game data, to give to others. Its [ReadMe](apps/riscos/ReadMe) says how to add the data.

## Playing via SDL3 (e.g. Linux/macOS)

With CMake and SDL3 installed:

    cmake -S . -B build/cmake
    cmake --build build/cmake
    build/cmake/StuntCarRacer

Saved leagues and the track records are in `~/Library/Application Support/StuntCarRacer/`.

## Keys

| Where | Key | Action |
|---|---|---|
| Title | any key | go on |
| Menus | up, down or a digit | choose a line |
| | Space or Return | accept it |
| | Shift and Escape | leave the program (Archimedes) |
| Before a race | left, right | turn the track |
| | Space | start |
| Race | cursor keys | drive |
| | Space | boost |
| | P | pause |
| | Escape | give up, which loses a league race |

A joystick does as well as the cursor keys, with its button for Space. On SDL3 builds a gamepad works too. In a race its right trigger accelerates, the left one brakes or reverses, the left stick or direction pad steers and the four main buttons boost. In the menus the stick or direction pad chooses and a main button accepts. You still need the keyboard to type names, pause and give up. On the Archimedes the joystick's driver must provide `Joystick_Read`, and this is not tested.

On SDL3 builds, close the window to leave.

## Documentation

- [Status](docs/status.md): what works and how far it is checked.
- [Development](docs/development.md): the code, building, releases and tools.
- [Testing](docs/testing.md): comparisons with the original, and the benchmark.

## Licence

The port's code is released under the MIT licence; see `LICENSE`. The original game, its data and its design are not covered and remain the property of their owners.
