# Shadow-X lighting: design

## Goal
A small program that switches the Shadow-X's built-in lighting to match what the PC is doing.

## States
One state is shown at a time. The highest one that applies wins.

| Priority | State | Starts when | Ends when | Keys |
|---|---|---|---|---|
| 1 | Game | A listed game is running | The game closes | Game keys bright red, others dim white (still picture) |
| 2 | Music | Feishin is playing | Paused or stopped for 5 s | Built-in music effect, brighter purple |
| 3 | Typing | A key is pressed | 15 s with no key press | Built-in ripple, brighter purple |
| 4 | Idle | Nothing else applies | | Caispring Surging, darker duller purple |

Starting colours, to tune by eye: idle (70, 25, 100); ripple and music (165, 60, 255).

## Parts
C++, built with Visual Studio 2022, Windows only, no third-party libraries. Starts at login.

| Part | Does | Uses |
|---|---|---|
| state | Picks the state from three yes/no inputs and the time. No Windows code. | nothing |
| keyboard | Sends lighting commands to the keyboard | Windows HID functions |
| detect | Reports: game running, music playing, key pressed | process list, Windows audio sessions, Raw Input |
| audio | Turns PC sound into the levels the music effect needs | WASAPI process loopback: the music player's sound only (Windows 10 2004+) |
| main | Loop that connects the parts | all of the above |
| games file | Game process name and its red keys | plain text |

## Rules
- The EPOMAKER Driver must be closed; the program talks to the keyboard directly.
- Lighting settings are written only when the state changes (they are stored in flash).
- The program never uploads pictures. The user draws them in the EPOMAKER app (User Picture, 3 slots); the program only selects a slot. (Changed 12-13: an upload factory-reset the keyboard, screen included.)
- Key detection records that a key was pressed, never which one. It is off while a game runs.
- If the keyboard is unplugged, wait and reconnect, then apply the current state.
- On exit, set the idle look.

## Power and memory (added 12-13)
- The run loop sleeps until something happens: a key message, the stop event, or a timer. No 30 ms polling outside music mode.
- Timers: the state machine reports when the next timeout is due. Game and music are checked about every 2 s.
- Only music mode ticks fast. Sound capture runs only then.
- Prefer fixed-size buffers over per-tick allocation.

## Keyboard facts (from research; each to be confirmed during the build)
- USB 3151:4015, vendor HID interface, 64-byte feature reports with a bit-7 checksum.
- 0x07 sets mode, speed, brightness, colour. 0x87 reads it back.
- Mode 5 is ripple, mode 13 shows a saved User Picture; the option value picks the slot (0..2).
- 0x0D carries music levels.
- Still unknown: the mode numbers for Caispring Surging and the music effect, and the music level format.

## Testing
- state: automated tests with made-up inputs and times.
- keyboard: a dry-run switch prints the bytes without sending them. Before the first real write,
  read and save the current lighting settings.
- Each command is tried once by hand and checked by eye before the loop uses it.

## Limits
- Keys pressed during music do not light up (tested in the built-in mode: no change).
- Moving effects take one colour. The stock firmware cannot store a key animation.
- Games share 3 picture slots, so a shared slot lights every key any of its games uses.

## Not included
Screen control (the combined screen animation is uploaded once by hand), custom firmware, a settings window.

## Build order
1. keyboard: read settings. 2. Set idle and ripple. 3. state and typing. 4. Game mode. 5. Music. 6. Start at login.
