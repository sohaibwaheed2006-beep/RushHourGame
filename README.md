# Rush Hour: City Taxi

A taxi game written in **8086 assembly language** for **emu8086**. It was built as a semester project for *Computer Organization & Assembly Language (COAL)*.

Drive a cab through a 20 × 20 city. Pick up passengers, drop them at the green target, dodge traffic, trees and pedestrians, grab bonus cash and keep an eye on your fuel.

**Play it in the browser:** `<VERCEL LINK>`

![Gameplay](docs/game.png)

| Two-player duel | Main menu | How to play |
|---|---|---|
| ![Two-player duel](docs/duel.png) | ![Main menu](docs/menu.png) | ![How to play](docs/help.png) |

## Features

- **Three single-player modes**
  - **Career:** beat the clock. Every level-up adds 15 seconds.
  - **Time Attack:** start with 40 seconds. Every drop-off adds 8 seconds.
  - **Endless:** no clock, but one crash ends the shift.
- **Two-player duel on one keyboard:**
  - Player 1 drives the yellow cab with **W A S D + SPACE**.
  - Player 2 drives the red cab with **arrow keys + ENTER**.
  - Both share the city and the passengers. Whoever has the most points when the clock hits 0 wins.
  - Each player has their own panel, fuel and target. Driving into the other cab counts as a crash, and a cab with an empty tank stalls.
- **Two cabs:**
  - **Yellow:** tree -4, car -2.
  - **Red:** tree -2, car -3.
- **Three difficulty levels** that change the number of trees and traffic cars and how fast the traffic moves.
- **Traffic AI:** cars drive along the roads, turn at random and steer around obstacles.
- **Fuel system:** every move burns fuel. Refill at the fuel pumps (`F` in emu8086) or the shift ends.
- **Levels:** every 3 drop-offs bring more traffic and faster drivers.
- **Fast-delivery tip:** drop a passenger within 20 s of picking them up for +5.
- **Target compass** that shows how far the drop-off is, for example `11 W  8 S`.
- **Hall of Fame:** the top 10 scores, saved to `RHSCORES.DAT` and kept between runs.
- Pause, sound on/off, a full-colour HUD and a map legend.

## Controls

| Key | Single player | Two-player duel |
|---|---|---|
| W A S D | drive | player 1 drives |
| Arrow keys | drive | player 2 drives |
| SPACE | pick up (stand **next to** a passenger) / drop off (stand **on** the target) | player 1 picks up / drops off |
| ENTER | (not used) | player 2 picks up / drops off |
| P | pause / resume | pause / resume |
| M | sound on / off | sound on / off |
| ESC | end the shift | end the duel |

In DOSBox and in the browser, the city is drawn with the game's own pixel art:
- buildings with a flat roof and a brick or sand front wall with windows and doors
- lane lines on the two-lane roads
- cabs and traffic cars that face the way they drive (side view when driving left or right, back or front view when driving up or down); the cab has a roof sign and a checker band
- leafy trees, gold `$` coins, fuel pumps, passengers waving for a cab, and a pin on the drop-off target

In emu8086, which has no VGA font support, the game falls back to plain characters: the cab is a checker band with an arrow (`▒►`) that points the way it is driving, a car is `■■`, a passenger `☻`, a tree `♣` and a fuel station `F`.

Each target blinks. In single player it is green. In a duel each target has the colour of its own cab, yellow or red, and the side panel shows each player's target symbol next to the direction to it.

## Scoring

| Event | Points |
|---|---|
| Start of every shift | 20 (fare money) |
| Passenger dropped off | +10 |
| Drop-off within 20 s | +5 tip |
| Bonus cash `$` | +10 |
| Pedestrian hit | -5 |
| Tree hit | -4 yellow / -2 red |
| Car hit | -2 yellow / -3 red |

The shift ends when the time runs out, the tank is empty or the score drops below 0.

## How to run

### emu8086

1. In emu8086, use **file → open** to open `src/RUSHHOUR.asm`. Keep all the `.inc` files in the same `src` folder, because emu8086 looks for included files next to the main file. Do not paste the code into a new window. An unsaved window has no folder, so emu8086 cannot find the `.inc` files and stops with `file not found: C:\emu8086\inc\constants.inc`.
2. Click **compile** and wait. Compiling takes a few minutes (3 to 8 on our laptop), and the window looks busy in the meantime. The note `entry point not set!` is harmless, because `main` is the first code in the code segment, so the program starts there. Then click **emulate**, then **run**.
3. In the emulator window, set the speed slider to the fastest setting and click the emulator screen so it receives the keyboard.

The game uses the 80 × 25 colour text screen, so open **view → emulator screen** if it is not already shown.

### DOSBox

Copy `web/RUSHHOUR.EXE`, or the EXE that emu8086 builds, into a folder and run:

```
mount c <that folder>
c:
RUSHHOUR.EXE
```

### Browser

The `web/` folder is a static website. It runs the game in DOSBox compiled to WebAssembly, using [js-dos](https://js-dos.com). `vercel.json` tells Vercel to serve that folder.

To rebuild `web/RUSHHOUR.EXE` after changing the source:

```
python tools/build_web.py
```

The script joins `src/RUSHHOUR.asm` and its `.inc` files, converts them to FASM syntax, and assembles them with the `FASM.EXE` that comes with emu8086 (`C:\emu8086\fasm\FASM.EXE`).

## How it works

| Part | What it does |
|---|---|
| **Video** | Writes straight into text-mode video memory at `B800:0000`. Each character is 2 bytes, `[ASCII][colour]`, at offset `(row × 80 + col) × 2`. Blinking is turned off (`INT 10h / AX=1003h`) to allow 16 background colours. |
| **Rendering** | The full city is drawn once. After that, only the cells that change are repainted (`RedrawCell`): the cell a car leaves and the cell it enters. Moving entities are drawn on top of the map tiles. |
| **Map** | A 400-byte array (`y × 20 + x`). Tile codes 0–4 are road, building, tree, bonus and fuel. Each code indexes three look-up tables: first character, second character and colour. Road and building cells use a picture number from `cellLook` instead. `BuildLooks` fills it once at start-up by checking each cell's neighbours: a lane line where exactly two lanes run side by side, and for buildings the left, middle and right parts, with the top row as the roof and the row below as the front wall. |
| **Game loop** | Each frame runs the clock, then the waiting keys (`INT 16h / AH=01h`, without waiting), then traffic every N frames, then redraw, then the rules check, then a 40 ms wait (`INT 15h / AH=86h`). |
| **Clock** | `INT 21h / AH=2Ch` gives the real-time seconds. A game second is counted when that value changes, and pause time is skipped. |
| **Random numbers** | A linear congruential generator, `seed = seed × 25173 + 13849`, seeded from the BIOS tick counter (`INT 1Ah`). |
| **Hall of Fame** | A sorted insert into parallel arrays. The whole 141-byte table is saved and loaded with DOS file functions (`3Ch`, `3Dh`, `3Fh`, `40h`, `3Eh`). |
| **Two players** | Everything about one cab (position, fuel, score, passenger, target, name) is a 32-byte block. The game code always works on the *active* block. In a duel, `SelectPlayer` switches players by copying the active block into its save slot and loading the other one (`REP MOVSB`). Drawing and collisions read the inactive player straight from its slot (`[si+PO_X]` …). |
| **Keyboard** | Each frame handles every waiting key, up to 4, so two players on one keyboard both get their turn. |
| **Game pictures** | On a VGA card (detected by its BIOS signature `55h AAh` at `C000:0000`), the 39 characters `80h`–`A6h`, which the game never prints, are redrawn as pixel art with `INT 10h / AX=1100h` (load user font, 16 bytes per character). Most pictures are two characters wide, which is one 16 × 16 map cell. The game then copies the new character codes over its character tables, so the same drawing code shows the pictures. Without VGA, as in emu8086, the normal characters are used. |
| **Colours** | Also on VGA only, `INT 10h / AX=1002h` points colour *i* at colour register *i*, and `AX=1012h` loads 16 tuned RGB colours: asphalt grey, taxi yellow, and the unused colours 5 and 6 become brick and sand for the buildings. Setting the video mode at exit restores the normal colours. |
| **Blinking targets** | `INT 21h / AH=2Ch` also returns hundredths of a second. When the half second changes, only the target cells are repainted in their other colour. |
| **Sound** | Programs PIT channel 2 (ports `42h`/`43h`) and switches the PC speaker on through port `61h`. |
| **Own interrupt** | At start-up the game saves entry `60h` of the interrupt vector table (`0000:0180h`) and writes the address of its own handler there. `PutChar` then draws every character with `INT 60h`; the handler ends with `IRET`. `SetIntVector` gets its parameters **on the stack** (`[bp+4]`…`[bp+8]`, `RET 6`). The old vector is written back before the game exits. |

## COAL requirements covered

| Requirement (teacher's guidelines, Section 3) | Where |
|---|---|
| Procedures with parameter passing | registers everywhere (e.g. `CalcVidOfs`, `ReadName`); **stack** in `SetIntVector` |
| Stack operations, CALL/RET | every procedure; `RET 6` in `SetIntVector`, `PUSHF`/`IRET` in `PutChar` / `GameIntHandler` |
| Arithmetic, logic, shift | `MUL` in `Random` and `CalcVidOfs`, `DIV` in `PrintNum`, `SHL`/`SHR`, `NEG`, `XOR`, `OR` |
| String instructions | `REP MOVSB` (`SelectPlayer`, `InsertScore`), `REP STOSW` (`ClearScreen`), `LODSB`/`STOSW` (`PrintStr`) |
| BIOS / DOS interrupts | `INT 10h`, `16h`, `15h`, `1Ah`, `21h` |
| Custom interrupt handler / vector change | `vectors.inc`: our `INT 60h` |
| Arrays and addressing modes | `cityMap`, traffic arrays, `[bx+si]`, `[si+PO_X]`, `[bp+8]`, `es:[di]` |
| Direct video memory | `B800h` in `screen.inc`, `render.inc`, `vectors.inc` |
| File handling, multi-module | `RHSCORES.DAT` in `scores.inc`; 16 source files |

## Project structure

```
src/                 the game (emu8086 source) - open src/RUSHHOUR.asm
web/                 browser version (static site for Vercel)
  index.html           page layout
  style.css            page look
  play.js              starts the game in DOSBox (js-dos)
  RUSHHOUR.EXE         the game, built from src/
  favicon.svg          taxi icon for the browser tab
tools/build_web.py   rebuilds web/RUSHHOUR.EXE from src/
docs/                screenshots used in this README
vercel.json          Vercel settings (serves the web/ folder)
```

## Code map

`src/RUSHHOUR.asm` is the main file. It has an overview of the whole program and the `main` procedure, and it includes the other files in this order:

| File | What is inside |
|---|---|
| `constants.inc` | every `EQU`: map size, screen layout, tile codes, game rules, keys, colours |
| `data.inc` | the city map, look-up tables, the VGA pictures and colours, the player blocks, traffic, passengers, clock, hall of fame |
| `text.inc` | all text the game shows: title art, menus, labels, messages, help |
| `screen.inc` | low-level output to video memory: characters, strings, numbers, boxes, the VGA pictures and colours |
| `vectors.inc` | our own interrupt `INT 60h`: install, handler, restore (interrupt vector table) |
| `menus.inc` | title screen, single-player and duel setup, name input, help, hall of fame screen |
| `session.inc` | play → save score → report → play again, the end-of-game and duel reports |
| `gameloop.inc` | `RunGame` (the frame loop), new game setup, clock, keyboard, pause, game-over rules |
| `logic.inc` | driving, crashes, pick-up and drop-off, levels, messages |
| `world.inc` | the city: what is in a cell, traffic movement, spawning passengers, cars and cash |
| `players.inc` | two-player support: switching the active player block |
| `render.inc` | choosing the picture of each road and building cell, drawing the game screen, the map, cabs, cars, passengers and blinking targets |
| `hud.inc` | the side panel (score, time, fuel gauge, target compass, messages) and the game-over box |
| `scores.inc` | the hall of fame: sorted insert, loading and saving `RHSCORES.DAT` |
| `utils.inc` | random numbers, keyboard helpers, PC speaker sound |

Every file starts with a header with three parts: what the file does, its **key ideas** (the assembly concepts it uses), and a list of its procedures. `RUSHHOUR.asm` also has a **where to find what** guide that points from each topic (video memory, own interrupt, file handling, sound and so on) to its file and procedure. Every procedure starts with the same header: *Purpose*, *Input*, *Output*, and where useful *Calls* and *Steps*. Longer procedures are split into numbered steps that match the header. Labels inside a procedure start with a short prefix of its name, for example `rg_` for `RunGame`, because emu8086 labels are global.

## Group

| Member | Roll no |
|---|---|
| **Muhammad Sohaib** | FA24-BSE-104 |
| **Muntaha Hammad** | &lt;ROLL NO&gt; |

COAL semester project, COMSATS University Islamabad, Wah Campus.
