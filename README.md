# AgIsoWolfenstein

A small Wolfenstein-style shooter that runs as an ISOBUS ECU and is drawn by a Virtual Terminal. The enemies are scarecrows.

![A scarecrow in a brick corridor](docs/screenshot.png)

The ECU keeps the game state and decides which walls are visible. The VT holds every possible wall piece in its object pool and only shows or hides them, so no picture ever crosses the bus.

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

Start a VT on the same bus, for example AgIsoVirtualTerminal with the Proemion CANlink driver set to `localhost:30006`.

## Controls

| Action | Soft key | AUX-N function |
|---|---|---|
| Step forward / back | Fwd, Back | Move (analogue, returns to 50 %) |
| Turn 90° left / right | Left, Right | Turn (analogue, returns to 50 %) |
| Shoot | FIRE | FIRE (momentary switch) |
| New game | New | |

AUX-N needs a VT with an assignment screen. The soft keys always work.

## Files

| Path | What it is |
|---|---|
| `pool/make_pool.py` | Generates `pool/wolf.iop` and `src/ObjectIDs.hpp`. Run it after changing the graphics |
| `src/Game.cpp` | Map, rules and visibility, without ISOBUS |
| `src/VTGameClient.cpp` | VT input to actions, game state to VT commands |
| `tests/game_test.cpp` | Tests the rules and counts the commands per move |
| `docs/terv.md` | Design notes (Hungarian) |

To look at a scene without a bus, pass the visible objects to the pool generator and render the result with AgIsoVirtualTerminal's `vt-render`:

```sh
python pool/make_pool.py --preview scene.iop --show "$(build/Release/game_test 13 12 1)"
vt-render --pool scene.iop --out scene
```

## License

[WTFPL](LICENSE)
