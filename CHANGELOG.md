# Changelog

The text of each version is also the text of its release.

## 0.1.8

- Programs for Linux (x64) and macOS (Apple and Intel). They run in a terminal, without the window, and the keyboard works there too. No one has played on them yet, so please report how it goes.

## 0.1.7

- Slanted and straight steps are equally fast now, and walking with a held key is even.

## 0.1.6

- Slanted steps are slower, about as fast as straight ones while a key is held.

## 0.1.5

- Play with the keyboard: arrows or WASD to move, Space to shoot, while the program's window is the active one.
- Forward, back, left and right can each be assigned to an AUX-N button, besides the Move and Turn axes. An earlier assignment may have to be made again.
- A soft key turns yellow while it is pressed.
- The health bar is green above 80, red below 30 and yellow in between.
- The blue overalls are darker.

## 0.1.4

- No more macros. Terminals older than VT version 4 don't know the Execute Macro command, and each one could stop the game for 1.5 s.
- A detailed log, also in `log.txt` next to the program: the version of the VT, how fast it answers, the commands it doesn't answer, and what happens in the game. Send it if you report a problem.

## 0.1.3

- The technicians wear green, blue, red, yellow, black or white overalls, shuffled for every new game.
- A `readme.txt` in the zip, in English and Hungarian.

## 0.1.2

- The soft keys are in the right order on every VT with two columns of 4 to 8 keys. With 2 x 5 keys they were mixed up.

## 0.1.1

- A third mode: throw a big wrench at the service technician. The Mode key switches between the three.
- A window to choose the CAN adapter and to start and stop the game. It can also start the game by itself.

## 0.1.0

The first release: a Wolfenstein-style game that runs as an ISOBUS ECU and is drawn by a Virtual Terminal.

- Two modes: scarecrows to shoot at, or a green grump to throw snowballs at.
- Bar graphs for health, ammunition and enemies, the date and the play time.
- Played with the soft keys or an AUX-N joystick.
- Works with Proemion CANlink, PEAK, candleLight, Vector, Kvaser, CANsub, InnoMaker, TouCAN and SYS TEC adapters. Only the Proemion one has been tried.
