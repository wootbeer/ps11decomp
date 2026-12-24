# Project S-11 Decomp and Port

A decomp of **Project S-11** (Paragon 5 / Sunsoft, 2001, Game Boy Color), to become readable C and a native
port for Windows, Linux, the Steam Deck and Android on SDL3.

Unofficial fan project, not affiliated with the rights holders. **No game files are included.** You need
your own copy of the game.

## Status
Early: there is nothing to play yet. See [docs/PLAN.md](docs/PLAN.md).

- [x] The whole ROM builds from assembly back to the original, byte for byte (SHA-1 match)
- [x] Code told apart from data, about 18,000 instructions; playing in all eight levels found none missed
- [x] A test rig that runs the original with scripted input, the same every run
- [ ] Names: 407 of 413 routines, 164 variables so far
- [ ] Every routine as readable C, checked against the original. So far about 85% of the code: the
      ship, weapons, enemies, levels, mini bosses, the eight bosses and the sound (`game/`). The menus and story are left
- [ ] The SDL3 port, then its modern features

## Game Files
Put your ROM at `gamefiles/ps11.gbc`:

| File | SHA-1 |
|---|---|
| Project S-11 (USA) | `cbedd34a0c6a2f4e58d05f0bb6d54f7cbcda815c` |

## Building
See [BUILDING.md](BUILDING.md).

## Docs
- [docs/PLAN.md](docs/PLAN.md): the road map
- [docs/NOTES.md](docs/NOTES.md): how the game works

## License
The project's own code is GPL-3.0; see [COPYING](COPYING). The game itself remains the property of its rights
holders.
