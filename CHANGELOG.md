Changelog
=========

0.1.0
-----
The first release. The game plays as the original did; what is below under Added and Fixed is off by default unless it
says otherwise.

### Added
- Native versions for Windows, Linux, the Steam Deck and Android
- Keyboard, gamepad, touch and mouse control, with buttons of your choice and rumble
- A menu (Esc, F1, or Select + Start on a gamepad) with all settings
- Saved games: four places, and where you last quit
- Rewind and fast forward
- Choosing a level, with 3 to 5 ships in reserve
- Rapid fire; endless ships, armor or bombs
- Widescreen levels, with a choice of what is at the sides
- Smooth motion at your screen's frame rate, and a frame rate counter
- A tall picture for upright screens, and a turned one
- Filters: LCD grid, scanlines, soft, rounded pixels; the colors of the Game Boy Color's screen
- All sprites at once, without the flicker
- Volumes for music and effects, a softer tone, bass and treble
- The best score is kept
- Command line options for all settings, a level or a saved game to start with
- A log to send if something goes wrong. On Android: hold the app's icon, "Share a log"

### Changed
- The game pauses when you switch to another window or app, or the gamepad goes away (on by default, can be turned off)
- In the game's menus the gamepad's bottom button chooses and the right one goes back. In levels they fire and bomb
- Select + Start opens the port's menu

### Fixed
Bugs of the original, each with a switch under Gameplay, "Fixes of the original's bugs":
- Six items on the screen at once could hang the game
- The bomb spared some enemies
- The title menu showed wrong colors for a frame at each move
- Only one hit of each kind a frame counted against the ship, and things at the left edge could hit it from afar. With the
  fix the game is harder
