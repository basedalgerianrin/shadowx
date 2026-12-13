# ShadowX

Changes the lighting of the EPOMAKER Shadow-X according to what you are doing. Windows only,
keyboard plugged in by cable.

| When | The keyboard shows | Ends |
|---|---|---|
| A game in `games.txt` is running | That game's User Picture (slot 1-3) | the game closes |
| Feishin is playing | Music bars that follow Feishin's sound only | 3-5 s after pausing |
| You are typing | Ripple from each key press | 15 s after the last press |
| Otherwise | Caispring Surging, purple | |

Higher rows win.

## Before you start

- **Quit EPOMAKER Driver from the tray** and do not let it start with Windows. Both programs
  write to the keyboard. Its background service `iot_driver_v190.exe` can stay running after
  you quit, and it accepts commands from any website, so end it in Task Manager.
- Draw the game pictures in the EPOMAKER app (User Picture, slots 1-3). ShadowX only selects
  a slot. **Do not add picture uploading: that command factory-reset the keyboard.**
- Building needs Visual Studio 2022 with C++. The music bars need Windows 10 2004 or later.

## Commands

| To | Run |
|---|---|
| Build and run the tests | `build.bat` (stop ShadowX first, a running copy locks the exe) |
| Start at login, and start now | `install.bat` |
| Remove from login and stop | `uninstall.bat` |
| Stop now | `%LOCALAPPDATA%\ShadowX\shadowx.exe stop` |
| Start and watch what it does | `%LOCALAPPDATA%\ShadowX\shadowx.exe run` |
| Put back the lighting you had before | stop, then `%LOCALAPPDATA%\ShadowX\shadowx.exe restore` |

## Changing things

Stop ShadowX, edit, run `build.bat`, then run `install.bat` to start it again.

| What | Where |
|---|---|
| Games and their picture slots | `games.txt` (`name \| exe \| slot`, first running match wins) |
| Colours, speeds, brightness, music players | `src/core/settings.h` |
| 15 s typing and 5 s music timeouts | `src/core/state.h` |

## Files

Everything ShadowX runs from is in `%LOCALAPPDATA%\ShadowX`: the programs, a copy of
`games.txt`, `backup.bin` (your earlier lighting) and `shadowx.log`.

| Source | Does |
|---|---|
| `src/core` | Decisions and maths, no Windows calls, covered by `tests/` |
| `src/win` | Keyboard, key presses, games, sound, and the main loop (`app.cpp`) |

## Privacy

ShadowX notices that a key was pressed, never which one, and ignores keys while a game runs.
It records Feishin's sound only while the music bars are showing, and saves none of it.
