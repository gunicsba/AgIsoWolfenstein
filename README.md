# AgIsoWolfenstein

A small Wolfenstein-style shooter that runs as an ISOBUS ECU and is drawn by a Virtual Terminal. The enemies are scarecrows, or a green grump to throw snowballs at. The Mode key switches between the two, and the choice is kept in `theme.txt`.

There are twelve directions, 30° apart. In the slanted ones you step like a knight in chess, or one cell if a wall is in the way. A shot hits the nearest enemy near the middle of the view.

Food refills the ammunition and drinks the health: chocolate and beer, or cookies and milk.

![A scarecrow in a brick hall](docs/screenshot.png)
![The green grump in the snow](docs/screenshot_snow.png)

The ECU keeps the game state and decides which walls are visible. The VT holds a drawing of every wall and enemy as seen from every relative place, and the ECU only points it to the ones in the view, so no picture crosses the bus during the game. The object pool is about 520 kB. It is uploaded once, and the VT stores it.

> For a test bus or a virtual bus only. Don't connect it to a tractor.

## Build and run

```sh
cmake -S . -B build
cmake --build build --config Release
cd build/Release
./AgIsoWolfenstein
```

To build without downloading the CAN stack, add `-DFETCHCONTENT_SOURCE_DIR_CAN_STACK=<local AgIsoStack-plus-plus>`. It needs the Proemion CANlink driver.

It connects to a Proemion hub at `localhost:30006`. Choose another one with `--interface 192.168.1.50:30000`. For other adapters, configure with `-DCAN_DRIVER=...` and run with `--driver` and `--interface`.

`--vector` passes the object pool to the CAN stack as a `std::vector`, to test [AgIsoStack++ #1093](https://github.com/Open-Agriculture/AgIsoStack-plus-plus/issues/1093). With that bug the pool is never uploaded.

Start a VT on the same bus, for example AgIsoVirtualTerminal with the Proemion CANlink driver set to `localhost:30006`.

## Controls

| Action | Soft key | AUX-N function |
|---|---|---|
| Step forward / back | Fwd, Back | Move (analogue, returns to 50 %) |
| Turn 30° left / right | Left, Right | Turn (analogue, returns to 50 %) |
| Shoot | FIRE | FIRE (momentary switch) |
| New game | New | |
| Scarecrows or snowballs | Mode | |

When you are hit, a red bar shows which side the shot came from and the VT beeps. The pictures hang only on the walls to your left and right, never on the one ahead.

AUX-N needs a VT with an assignment screen. The soft keys always work.

## Files

| Path | What it is |
|---|---|
| `pool/make_pool.py` | Generates `pool/wolf.iop` and `src/ObjectIDs.hpp`. Run it after changing the graphics |
| `src/Game.cpp` | Map, rules and visibility, without ISOBUS |
| `src/SceneRenderer.cpp` | Prepares each view in a hidden frame and swaps the frames |
| `src/VTGameClient.cpp` | VT input to actions, game state to VT commands |
| `tests/game_test.cpp` | Tests the rules and that every view fits in a frame |
| `docs/terv.md` | Design notes (Hungarian) |

To look at a scene without a bus, pass the drawings in the view to the pool generator and render the result with AgIsoVirtualTerminal's `vt-render`:

```sh
python pool/make_pool.py --preview scene.iop --show "$(build/Release/game_test 13 3 9 0)"
vt-render --pool scene.iop --out scene
```

## License

[WTFPL](LICENSE)
