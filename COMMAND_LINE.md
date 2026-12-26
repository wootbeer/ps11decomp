# Command Line

For shortcuts, Steam launch options and frontends like ES-DE, Playnite or LaunchBox. On Windows and Linux; Android has the menu.
```
ProjectS11 [options] [ROM file]
```

## Starting
| Option | |
|---|---|
| `--rom <file>` | This ROM, or a zip of it. It is checked and kept, so it is needed only once. A file name on its own does the same |
| `--level <1-8>` | Straight into a level |
| `--continue` | Go on from where you last quit, if that was in a level |
| `--load <1-4>` | Go on from a saved game |
| `--fullscreen`, `--windowed` | Full screen, or a window |
| `--list-settings` | Every setting, its values, and what it is now |
| `--data <folder>` | Keep the settings, saved games and ROM in this folder |
| `--version`, `--help` | |

## Settings
```
--<setting>=<value>
--set <setting>=<value>
```
For example:
```
ProjectS11 --wide=on --filter=scanlines --all-sprites=on --volume=7
```
Capitals don't matter, nor whether it is `full-screen`, `full_screen` or `fullscreen`. A switch is `on` or `off` (`yes`, `no`, `true`,
`false`, `1` and `0` too); its name alone turns it on. Settings given here are kept, as if you had changed them in the menu. If one
isn't understood, the game says so and starts anyway.

| Setting | Values | |
|---|---|---|
| `full-screen` | on, off | |
| `window-width`, `window-height` | a number | Give both |
| `wide` | on, off | Widescreen |
| `sides` | ground, fade, color | At the sides of the wide field: the ground, a fade into the level's most common color, or that color |
| `sides-dim` | 0 to 10 | How much darker the sides are |
| `tall` | on, off | Tall picture on upright screens |
| `turn` | off, left, right | Turn the picture |
| `turn-pad` | on, off | Turn the gamepad with it |
| `scale` | whole, fit | Whole pixels, or as large as it fits |
| `filter` | none, grid, scanlines, smooth, rounded | rounded: smooth edges, and shades in place of checkerboards |
| `smooth-motion` | on, off | The ground and all on it move evenly, with as many pictures a second as your screen shows |
| `show-fps` | on, off | Pictures a second, in the corner |
| `lcd-colors` | on, off | The colors of the Game Boy Color's screen |
| `all-sprites` | on, off | All at once, no flicker |
| `volume`, `music`, `effects` | 0 to 10 | |
| `tone` | plain, soft, softer | Less of the harsh highs: soft from 6 kHz up, softer from 3 kHz |
| `bass`, `treble` | -5 to 5 | 2 dB a step |
| `mouse` | on, off | The ship flies to the pointer; left fires, right drops a bomb, middle opens the menu |
| `mouse-fast` | on, off | With the mouse the ship is much faster than in the original |
| `rapid-fire` | on, off | |
| `endless-lives`, `endless-armor`, `endless-bombs` | on, off | |
| `start-lives` | 3 to 5 | Ships in reserve with `--level` or "Choose a level" |
| `rewind`, `fast-forward` | on, off | Their buttons |
| `rumble` | on, off | |
| `pause-away` | on, off | Pause when you switch away |
| `fix-six-items`, `fix-ship-hits`, `fix-bomb`, `fix-menu-flash` | on, off | Fixes of the original's bugs |
| `slot` | 1 to 4 | The place for quick save and load |
| `touch-off` | on, off | On: never show the touch buttons |
| `touch-size` | normal, small, large | |
| `touch-look` | normal, faint, strong | |
| `touch-mirrored` | on, off | The stick on the right |
| `touch-raised` | 0 to 3 | How high the buttons are |
| `touch-buzz` | on, off | Only phones |

What each button does is changed in the menu, under Buttons.

## Where Things Are Kept
In the program's own folder, as long as `portable.txt` is there: `settings.txt`, the saved games, the logs, and the ROM in `gamefiles`. The
program makes `portable.txt` at the first start.

They are in your user folder instead (`%APPDATA%\wootbeer\Project S-11` on Windows, `~/.local/share/wootbeer/Project S-11` on Linux) if
- you have settings there from an earlier version,
- you took `portable.txt` away, or
- the program's folder can't be written to, as in Program Files.

To switch, close the game, copy the files over if you want to keep them, and add or delete `portable.txt`. Any file with that name does.
