# AgIsoWolfenstein

[![Build](https://github.com/gunicsba/AgIsoWolfenstein/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/gunicsba/AgIsoWolfenstein/actions/workflows/build.yml)

A small Wolfenstein-style shooter that runs as an ISOBUS ECU and is drawn by a Virtual Terminal. The enemies are scarecrows to shoot at, a green grump to throw snowballs at, or service technicians in overalls of every colour to throw a big wrench at. The Mode key switches between them, and the choice is kept in `theme.txt`.

There are twelve directions, 30° apart. In the slanted ones you step like a knight in chess, or one cell if a wall is in the way. A shot hits the nearest enemy near the middle of the view. Food and drinks are left for later while you have more than 90 of what they give. The health bar is green above 80, red below 30 and yellow in between. The clock starts with your first move and stops when the game ends.

Food refills the ammunition and drinks the health: chocolate and beer, cookies and milk, or a toolbox and coffee.

![A scarecrow in a brick hall](docs/screenshot.png)
![The green grump in the snow](docs/screenshot_snow.png)
![The service technician in the workshop](docs/screenshot_wrench.png)

The ECU keeps the game state and decides which walls are visible. The VT holds a drawing of every wall and enemy as seen from every relative place, and the ECU only points it to the ones in the view, so no picture crosses the bus during the game. The object pool is about 825 kB. It is uploaded once, and the VT stores it.

> For a test bus or a virtual bus only. Don't connect it to a tractor.

## Download

The programs for Windows, Linux (x64) and macOS (Apple and Intel) are on the [releases page](https://github.com/gunicsba/AgIsoWolfenstein/releases). Unpack the whole archive and start a VT on the same bus.

### Windows

Start `AgIsoWolfenstein.exe`. A small window opens. Choose the CAN adapter and its address or number there, and press Start. The game then appears on the VT. The window can also start the game by itself the next time. The choices are kept in `settings.txt`.

### Linux and macOS

There is no window here, the game runs in the terminal, and the keyboard works there too. Ctrl+C stops it.

```sh
tar -xzf AgIsoWolfenstein-*.tar.gz
cd AgIsoWolfenstein-*/
./AgIsoWolfenstein --interface 192.168.1.50:30000
```

For SocketCAN on Linux, set up the adapter first:

```sh
sudo ip link set can0 up type can bitrate 250000
./AgIsoWolfenstein --driver socketcan --interface can0
```

The macOS program isn't signed by a registered developer, so macOS may refuse to start it. This allows it: `xattr -d com.apple.quarantine AgIsoWolfenstein`. A PEAK adapter needs the PCBUSB library from [mac-can.com](https://www.mac-can.com).

### Releases

Pushing a tag like `v0.1.0` makes a new release, with the text of that version from [CHANGELOG.md](CHANGELOG.md). Every other push is built too, and the programs are attached to its run.

## Build and run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The program is in `build/Release` on Windows and in `build` on Linux and macOS.

To build without downloading the CAN stack, add `-DFETCHCONTENT_SOURCE_DIR_CAN_STACK=<local AgIsoStack-plus-plus>`. It needs the Proemion CANlink driver. The CANsub driver downloads a library too, `-DFETCHCONTENT_SOURCE_DIR_CANSUB=<local copy>` avoids that.

On Windows the program opens the window. With any option it runs in the terminal instead, and on Linux and macOS it always does.

It connects to a Proemion hub at `localhost:30006`. Choose another one with `--interface 192.168.1.50:30000`.

Other CAN adapters are chosen with `--driver` and `--interface`. `--help` lists the ones in the build and whether their drivers are installed:

| Adapter | Options |
|---|---|
| PEAK PCAN-USB | `--driver peak --interface 1` (or `pcan`) |
| candleLight | `--driver candle --interface 0` (or `gs_usb`) |
| Vector | `--driver vector --interface 0` |
| Kvaser | `--driver kvaser --interface 0` |
| CANsub | `--driver cansub --interface <host>@1` |
| InnoMaker | `--driver innomaker --interface 0` |
| TouCAN | `--driver toucan --interface <serial number>` |
| SYS TEC | `--driver systec` |
| SocketCAN (Linux) | `--driver socketcan --interface can0` |

Only the Proemion one has been tried with the game so far.

`--vector` passes the object pool to the CAN stack as a `std::vector`, to test [AgIsoStack++ #1093](https://github.com/Open-Agriculture/AgIsoStack-plus-plus/issues/1093). With that bug the pool is never uploaded.

Start a VT on the same bus, for example AgIsoVirtualTerminal with the Proemion CANlink driver set to `localhost:30006`.

## Controls

| Action | Soft key | Keyboard | AUX-N function |
|---|---|---|---|
| Step forward / back | Fwd, Back | Up, Down or W, S | Fwd, Back (momentary switches) or Move (analogue, returns to 50 %) |
| Turn 30° left / right | Left, Right | Left, Right or A, D | Left, Right (momentary switches) or Turn (analogue, returns to 50 %) |
| Shoot | FIRE | Space | FIRE (momentary switch) |
| New game | New | | |
| Scarecrows, snowballs or wrenches | Mode | | |

A soft key turns yellow while it is pressed, on the VT, the keyboard or a joystick.

The keyboard works on Windows while the game runs from the window and that window is the active one, and in the terminal on Linux and macOS. A terminal only repeats the last key pressed, so two keys can't be held there at once.

When you are hit, a red bar shows which side the shot came from and the VT beeps. The pictures hang only on the walls to your left and right, never on the one ahead.

AUX-N needs a VT with an assignment screen. The soft keys always work.

## Files

| Path | What it is |
|---|---|
| `pool/make_pool.py` | Generates `pool/wolf.iop` and `src/ObjectIDs.hpp`. Run it after changing the graphics |
| `src/Game.cpp` | Map, rules and visibility, without ISOBUS |
| `src/SceneRenderer.cpp` | Prepares each view in a hidden frame and swaps the frames |
| `release/readme.txt` | The instructions in the released zip |
| `src/ControlWindow.cpp` | The window on Windows. It runs the game as a second process |
| `src/TerminalKeyboard.cpp` | The keyboard on Linux and macOS |
| `src/CommandMonitor.cpp` | Logs the commands the VT doesn't answer, or answers slowly |
| `src/KeyLights.cpp` | The background of the pressed soft keys |
| `src/GameLogger.cpp` | Writes the log to the window or terminal and to `log.txt` |
| `src/VTGameClient.cpp` | VT input to actions, game state to VT commands |
| `tests/game_test.cpp` | Tests the rules and that every view fits in a frame |
| `tests/terminal_test.py` | Tests the start, the keys and the stop in a terminal on Linux and macOS |
| `docs/terv.md` | Design notes (Hungarian) |

To look at a scene without a bus, pass the drawings in the view to the pool generator and render the result with AgIsoVirtualTerminal's `vt-render`:

```sh
python pool/make_pool.py --preview scene.iop --show "$(build/Release/game_test 13 3 9 0)"
vt-render --pool scene.iop --out scene
```

## AI usage disclaimer

This project is 100 % generated by Claude: the code, the graphics, the tests and this text. The author only gave the ideas. :)

## License

[WTFPL](LICENSE)
