# Project S-11 Decomp and Port

A decomp of **Project S-11** (Paragon 5 / Sunsoft, 2001, Game Boy Color) into readable C, and a native
port for Windows, Linux, the Steam Deck and Android on SDL3.

Unofficial fan project, not affiliated with the rights holders. **No game files are included.** You need
your own copy of the game.

## Status
The whole game plays, as the original did, with modern features to turn on if you like. What is left is in
[docs/PLAN.md](docs/PLAN.md).

- [x] The whole ROM builds from assembly back to the original, byte for byte (SHA-1 match)
- [x] The whole game as readable C, checked against the original: played side by side for 150,000 frames, all of
      memory is the same in every one
- [x] The SDL3 port for Windows, Linux, the Steam Deck and Android. New: not yet tried on many machines
- [x] Modern features, off by default

## Download
Get the latest version from [Releases](https://github.com/wootbeer/ps11decomp/releases) (none yet: until then, a build from
[Actions](https://github.com/wootbeer/ps11decomp/actions)). What changed is in [CHANGELOG.md](CHANGELOG.md).

- **Windows**: the `windows-x64` download. Extract it and start `ProjectS11.exe`
- **Linux**: the `linux-x64` download, the same way. It needs nothing installed
- **Steam Deck**: the `linux-x64` download. In Desktop Mode, extract it and add `ProjectS11` to Steam with "Add a Non-Steam
  Game". No Proton is needed. Start it once in Desktop Mode to choose the ROM, or put the ROM in `gamefiles` first
- **Android**: install the APK. [Obtainium](https://github.com/ImranR98/Obtainium) can keep it updated: add
  `https://github.com/wootbeer/ps11decomp`

Settings, saved games and the ROM stay in the program's folder (`portable.txt`), so it can go on a USB stick or be moved. On
Android they are in the app. [COMMAND_LINE.md](COMMAND_LINE.md) has the details, and the options for shortcuts and frontends.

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
| (port) Menu | | Esc, F1 | Select + Start |
| (port) Rewind | | R | Left trigger |
| (port) Fast forward | | F | Right trigger |
| (port) Quick save, quick load | | F5, F9 | |

Outside the levels the gamepad's A and B change places, so that A (south) chooses.

With **Mouse steers the ship** on (in the menu under Gameplay), the ship flies to the pointer at its usual speed; the left
button fires, the right one drops a bomb, the middle one opens the menu. In the game's own menus the wheel moves, left
chooses and right goes back. **Faster than the original** has the ship keep up with the pointer; that is easier. The port's menu always takes the mouse.

The keyboard's and gamepad's buttons can be changed in the menu. F11 or Alt+Enter: full screen. On a touch screen, a stick appears under your
left thumb, the buttons on the right and the menu at the edge; **Touch buttons** in the menu changes their size, look, side and height,
or turns them off.

## Modern Features
In the menu, which stops the game. Without them the game plays exactly as the original did.

- **Save and load**: four places, at any moment in a level. The game also keeps where you were when you quit
- **Rewind** and **fast forward**, held down. Turn them on under Play first
- **Choose a level**, with 3 to 5 ships in reserve
- **Smooth motion**: the original's ground moves in jumps of a pixel, which shakes on a large screen. Here it and everything
  on it move evenly, with as many pictures a second as your screen shows. The game's own speed and rules stay the same
- **Widescreen**, up to 16:9. In levels: more ground and what flies there on both sides of the field. The game is the same:
  the ship stays in the field, but you see what comes from the sides sooner. Choose what is there (the ground, a fade into
  the level's most common color, or that color) and how dark it is
- **Tall picture** for a phone held upright or a monitor on its side (tate): the field takes the whole width, with the
  status bar under it and the touch buttons below. **Turn the picture** left or right if the system doesn't do it, and
  the gamepad with it if it is part of the screen, as on a Steam Deck
- **Picture**: whole pixels or as large as it fits; LCD grid, scanlines or smooth; the colors of the Game Boy Color's
  own screen; rounded pixels; all sprites at once, without the flicker
- **Sound**: volumes for music and effects, a softer tone, bass and treble
- **Gameplay**: mouse control, rapid fire, endless ships, armor or bombs, rumble (gamepad, or the phone itself)
- **A pause** when you go to another window or app, or the gamepad goes away. The one thing that is on by default
- **Fixes of the original's bugs**, each with its own switch: the hang with six items, the bomb that spares some enemies,
  the title menu's flash, and what hits the ship (harder: the original counts one hit a frame of each kind)
- **Best score**, kept from levels played without the endless options

## If Something Goes Wrong
On Android, hold the app's icon and choose **Share a log**, then the app to send it with. The page that asks for the ROM has a
button for it too. On Windows and Linux, send `log.txt` from the game's folder, and `log-before.txt` if it crashed: that is
the start before. [Where they are](COMMAND_LINE.md#where-things-are-kept).

The log says which device or system it is, the settings, and what the game did. On Android it also has how the app ended
before, and the system's messages about this app alone. It is only text, has no ROM or saved games in it, and goes nowhere unless you send it.

## Building
See [BUILDING.md](BUILDING.md).

## Docs
- [COMMAND_LINE.md](COMMAND_LINE.md): options, and where things are kept
- [docs/PLAN.md](docs/PLAN.md): the road map
- [docs/NOTES.md](docs/NOTES.md): how the game works
- [docs/RELEASING.md](docs/RELEASING.md): how a release is made

## License
The project's own code is GPL-3.0; see [COPYING](COPYING). The game itself remains the property of its rights
holders.
