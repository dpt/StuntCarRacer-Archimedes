# Status

What works, and how far it has been checked. [testing.md](testing.md) explains the comparisons with the original.

- Toolchain and hardware spike: working on an emulated A3000.
- Data extraction: works with the original PAL disk. It works with the Quartex cracked disk too. Both give the same title picture.
- 68000 reference: runs the original game on the Mac, including all eight tracks and a league race.
- Game code: maths, random numbers, track loading, the player's controls, car physics and position on the track, the engine's pitch, the opponent, collisions between the cars, damage, lap times and the end of a race are translated and match the original.
- Drawing: the view of the road and everything in front of it (dust, sparks, the car, wheels, flames, chains and messages) match the original pixel for pixel. The strips of tyre that the Amiga shows as hardware sprites are only checked by eye. The dashboard's instruments and the track preview match too, except that the port shows the icons for who leads and who won the last lap, which version 1.1 draws where they are never seen.
- Whole races: the port's own main loop matches the original's in every picture, on all eight tracks.
- Front end: the menus, the league for one to eight players, the results, the hall of fame and the files. Each page matches the original pixel for pixel, except the two pages about files, and so do the league's rules. Left out: the link to another computer, the index of 30 games on a disc, the moment in which a chosen line changes colour and the hidden key that skips a race.
- Title: the picture from the disk's loader, which the Amiga shows while it loads the game. The port shows it until a key is pressed. Checked by eye.
- Archimedes program: plays the whole game, with sound, on an emulated 8 MHz ARM2 with 2 MB. It draws about 23 pictures a second in a short practice race, from about 17 to 25 depending on the view. A whole league season, given up race by race, was played, saved and loaded again there. The joystick is not tested, and nothing has run on real hardware.
- ARM3: the same program runs on an emulated A5000 (25 MHz ARM3, RISC OS 3.10, 2 MB). A short practice race drew 50 pictures a second, the most that the display allows, and 39 in the heaviest view. The game itself runs at the same speed as on the ARM2. The league, saving and loading are not tested there.
- Mac program: plays the whole game, with sound.
