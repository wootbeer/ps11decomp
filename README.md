# Project S-11 Decomp and Port

A decomp of **Project S-11** (Paragon 5 / Sunsoft, 2001, Game Boy Color), to become readable C and a native
port for Windows, Linux, the Steam Deck and Android on SDL3.

Unofficial fan project, not affiliated with the rights holders. **No game files are included.** You need
your own copy of the game.

## Status
The whole game plays, as the original did. The modern features come next; see [docs/PLAN.md](docs/PLAN.md).

- [x] The whole ROM builds from assembly back to the original, byte for byte (SHA-1 match)
- [x] The whole game as readable C, checked against the original: played side by side for 150,000 frames, all of
      memory is the same in every one
- [x] The SDL3 port for Windows, Linux, the Steam Deck and Android. New: not yet tried on many machines
- [ ] Modern features, all off by default

## Game Files
You need the ROM of your own copy:

| File | SHA-1 |
|---|---|
| Project S-11 (USA) | `cbedd34a0c6a2f4e58d05f0bb6d54f7cbcda815c` |

The program asks for it at the first start: choose the file or its zip, or drop it on the window. Or put it in a
`gamefiles` folder beside the program. On Android the app asks for the file, a zip, or a folder to search.

## Controls
| Game Boy | In the game | Keyboard | Gamepad |
|---|---|---|---|
| Directions | Fly | Arrows, WASD | D-pad, left stick |
| B | Fire | Z, J, Space | A, X (south, west) |
| A | Bomb | X, K | B, Y (east, north) |
| Start | Pause | Enter | Start |
| Select | | Right Shift, Backspace, Tab | Back |

F11 or Alt+Enter: full screen. On a touch screen, a stick appears under your left thumb and the buttons on the right.

## Building
See [BUILDING.md](BUILDING.md).

## Docs
- [docs/PLAN.md](docs/PLAN.md): the road map
- [docs/NOTES.md](docs/NOTES.md): how the game works

## License
The project's own code is GPL-3.0; see [COPYING](COPYING). The game itself remains the property of its rights
holders.
