# Project S-11 Decomp and Port

A decomp of **Project S-11** (Paragon 5 / Sunsoft, 2001, Game Boy Color) into readable C, and a native port for Windows,
Linux, the Steam Deck and Android on SDL3.

Unofficial fan project, not affiliated with the rights holders. **No game files are included.** You need your own copy of
the game.

Over 20 years in the making, yes I did my original dump of this game a long time ago, now fully realized as a port.

- **Plays as the original did**, checked against it frame by frame. Everything new is a switch in the menu
- **Widescreen, smooth motion, saved games, rewind, touch and mouse control**, and [more](#features)
- **Byte-exact decomp**: the assembly made from your ROM builds back to the same ROM

## Download
Get the latest version from [Releases](https://github.com/wootbeer/ps11decomp/releases). What is new is in
[CHANGELOG.md](CHANGELOG.md). There is nothing else to install.

- **Windows** (10 or newer, 64-bit): extract the `windows-x64` zip and start `ProjectS11.exe`. If Windows says it doesn't
  know the program, choose "More info", then "Run anyway"
- **Linux** (64-bit, from about 2020 on): extract the `linux-x64` download and start `ProjectS11`
- **Steam Deck**: in Desktop Mode, extract the `linux-x64` download and add `ProjectS11` to Steam with "Add a Non-Steam
  Game". No Proton is needed. Start it once there to choose the ROM, or put the ROM in `gamefiles` first
- **Android** (5.0 or newer): install the APK. [Obtainium](https://github.com/ImranR98/Obtainium) can keep it updated: add
  `https://github.com/wootbeer/ps11decomp`

On Windows and Linux everything stays in the program's folder: settings, saved games and the ROM. To update, extract the
new version over the old one.

## Game Files
You need the ROM of your own copy:

| File | SHA-1 |
|---|---|
| Project S-11 (USA) | `cbedd34a0c6a2f4e58d05f0bb6d54f7cbcda815c` |

The program asks for it at the first start: choose the file or its zip, or drop it on the window. Or put it in the
`gamefiles` folder beside the program. On Android the app asks for the file, a zip, or a folder to search.

## Controls
| Game Boy | In the game | Keyboard | Gamepad |
|---|---|---|---|
| Directions | Fly | Arrows, WASD | D-pad, left stick |
| B | Fire | Z, J, Space | A, X (south, west) |
| A | Bomb | X, K | B, Y (east, north) |
| Start | Pause | Enter | Start |
| Select | | Right Shift, Backspace, Tab | Back |
| | **The port's menu** | Esc, F1 | Select + Start |
| | Rewind (turn it on first) | R | Left trigger |
| | Fast forward (turn it on first) | F | Right trigger |
| | Quick save, quick load | F5, F9 | |
| | Full screen | F11, Alt+Enter | |

The keyboard's and gamepad's buttons can be changed in the menu.

- **Touch**: a stick appears under your left thumb; the buttons are on the right, the menu at the edge. **Touch buttons** in
  the menu changes their size, look, side and height
- **Mouse**: turn on **Mouse steers the ship** under Gameplay. The ship flies to the pointer; left fires, right drops a
  bomb, middle opens the menu. In the game's own menus the wheel moves, left chooses, right goes back

## Features
All in the menu, and off unless it says otherwise.

**Picture**
- **Widescreen** levels, up to 16:9: more ground, and what flies there. The ship stays in the original's field. The sides can
  show the ground, fade into the level's color or be that color, as dark as you like
- **Smooth motion**: the ground and all on it move evenly, with as many pictures a second as your screen shows. The game's
  speed stays the same
- **Tall picture** for upright phones and monitors (tate), and a turned picture
- Filters: LCD grid, scanlines, soft, rounded pixels; the colors of the Game Boy Color's screen
- All sprites at once, without the flicker
- Whole pixels or as large as it fits, full screen, a frame rate counter

**Playing**
- **Save and load**, four places, at any moment in a level. The game also keeps where you were when you quit
- **Rewind** and **fast forward**
- **Choose a level**, with 3 to 5 ships in reserve
- Rapid fire, endless ships, armor or bombs
- Mouse control, at the ship's own speed or faster
- Rumble on gamepads and phones
- A pause when you switch away or the gamepad goes away (on by default)
- The best score, from levels played without the endless options

**Sound**
- Volumes for music and effects, a softer tone, bass and treble

**Fixes of the original's bugs**, each with its own switch: see [CHANGELOG.md](CHANGELOG.md)

Every setting is also a [command line option](COMMAND_LINE.md), for shortcuts and frontends.

## If Something Goes Wrong
Open an [issue](https://github.com/wootbeer/ps11decomp/issues) and add the log:
- **Android**: hold the app's icon and choose **Share a log**. The page that asks for the ROM has a button for it too
- **Windows, Linux**: `log.txt` in the program's folder. After a crash and a new start, `log-before.txt`

The log is text: your device or system, the settings, what the game did and, on Android, the system's messages about this app.
It has no ROM and no saved games in it, and goes nowhere unless you send it.

## The Decomp
- [x] The whole ROM builds from assembly back to the original, byte for byte
- [x] The whole game as readable C, played side by side with the original for 150,000 frames: all of memory is the same in
      every one

[BUILDING.md](BUILDING.md) says how to build the port, the ROM and the tests. [docs/NOTES.md](docs/NOTES.md) says how the game
works, [docs/PLAN.md](docs/PLAN.md) what was done and what is left, and [docs/RELEASING.md](docs/RELEASING.md) how a release is
made.

## License
The project's own code is free software under the GPL-3.0: see [COPYING](COPYING). SDL and the other parts it contains have
their own licenses, in [licenses](licenses). Project S-11 itself remains the property of its rights holders; nothing here
gives you a right to it.
