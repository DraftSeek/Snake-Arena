# SNAKE ARENA

A **贪吃蛇大作战 / slither.io**-style multiplayer snake game for Windows, written in
C++17 with pure Win32 + GDI. Single executable, no installer, no assets folder, no
runtime dependencies.

Double-click **Snake.exe** and play.

---

## The goal

This is not classic Snake. You are a snake head that **never stops moving forward**.
Steering only *rotates* you. Your body follows the path you have travelled, and it
gets **longer and thicker** as you eat. You win by surviving and by making other
snakes run into *you* - when they do, their entire body bursts into food that you
can eat.

That is the loop that made the mobile hit 贪吃蛇大作战 addictive, and it is what
this game reproduces.

## Controls

| Action | Key |
|---|---|
| Steer | **Mouse** (the snake heads toward the cursor) |
| Steer (manual) | **A / D** or **Left / Right arrows** - spin at max turn rate |
| Boost | **Space** or **hold Left Mouse Button** |
| Restart | **R** |
| Pick a skin | Click a card on the title screen, or **A / D**, then **Enter** |
| Quit | **Esc** |
| Fullscreen | **F11** |

## Rules

- **Running into another snake's body kills you instantly.** No health, no second chance.
- **Running into the arena wall kills you.**
- **Boost burns your mass** and vents it behind you as edible pellets. It is a risk:
  you get faster and can cut people off, but you get smaller and weaker.
- When any snake dies its whole body **converts into food**, so a big kill is a
  giant meal. This is the core of the game.
- You cannot shrink below a floor (length 8), so you can never boost yourself to death.
- Larger snakes are slower to turn relative to their size, so giants are beatable.

## Features

- **14 snakes** in one arena - you plus 13 AI opponents with distinct skins.
- **Bot AI** that scores a fan of candidate headings against nearby food, walls and
  other snakes, hunts smaller snakes, and boosts when chasing.
- **10 skins** with live preview on the title screen.
- **Curved, glowing arena** with a grid floor and a boundary that tints red as you approach.
- **Minimap** showing your position and nearby rivals; the world is circular, not square.
- **Live leaderboard** ranked by length, with your row highlighted.
- **Kill feed** ("KAA KILLED TWISTER", "SERPENT CRASHED").
- **Camera that zooms out as you grow**, so a giant can still see to steer.
- Particles, screen shake, boost glow, death explosion, and a body that scatters
  into a rainbow trail of food.
- Fully procedural rendering - **no image files at all**, so the exe is self-contained.

## Running it

```
Snake.exe
```

Or use **PLAY.bat**.

The game runs at a fixed 60 Hz simulation step with a 1280x720 internal framebuffer,
scaled smoothly to any window size. Resize the window freely — it letterboxes to
preserve the aspect ratio.

### Rendering / flicker

The window is double-buffered and uses a **single-painter** model, which matters if
you ever touch the presentation code:

- The main loop renders into the framebuffer and composes the finished frame
  (scale + letterbox) into an off-screen back buffer, then calls `InvalidateRect`.
- `WM_PAINT` is the **only** thing that writes to the screen — a single `BitBlt`
  from the back buffer. Nothing else may paint.
- The window class has `hbrBackground = 0` (never erase the client) and
  `style = 0` (no `CS_*REDRAW`, no `CS_OWNDC`).

Two rules that were learned the hard way:

1. **Never paint the window from the main loop while `WM_PAINT` also paints.**
   Two painters racing on one surface is what produced the flicker the moment the
   window was left idle — with no input the loop spins flat out and issues blits
   far faster than the display, so each frame flashed.
2. **Never call `SetTimer(hwnd, 1, 1, 0)`.** WM_TIMER is a low-priority generated
   message and Windows only synthesises WM_PAINT when the message queue is
   otherwise empty; a 1 ms timer starves painting entirely (measured 116 WM_TIMER
   to 1 WM_PAINT in 3 seconds), leaving a black window.

Verify with the built-in audit, which samples the composed frame every tick and
counts how many were predominantly black:

```
Snake.exe --flick 900        # title screen, 900 frames, no input
Snake.exe --play --flick 900 # live match, 900 frames, no input
```

Both report `flick frames=900 blackFrames=0`.

## Building it

Requires a C++17 compiler. This project was built with **w64devkit (g++ 16.2.0)**.

```
build.bat
```

or manually:

```
python build.py
g++ -std=c++17 -O2 -Wall -Wformat -mwindows Snake.cpp -o Snake.exe ^
    -lgdi32 -luser32 -lwinmm -static -static-libgcc -static-libstdc++
```

### Source layout

`Snake.cpp` is **generated** — it is just the concatenation of the fragments in
`src/`. Edit the fragments, never `Snake.cpp` directly, then re-run `build.py`.

| File | Contents |
|---|---|
| `src/part01_core.h`   | math, xorshift RNG, colour helpers, the framebuffer (AA circles, glow, lines) |
| `src/part02_font.h`   | hand-built 5x7 bitmap font, A-Z / 0-9 / punctuation |
| `src/part03_world.h`  | all feel-tuning constants and the 10 skin palettes |
| `src/part04_sim.h`    | game state, path sampling, orb spawning, particles, match setup |
| `src/part05_update.h` | steering, bot AI, boost, collisions, the per-frame step |
| `src/part06_render.h` | arena, snakes, food, HUD, minimap, leaderboard, menus |
| `src/part07_main.h`   | Win32 shell, input, letterboxed presentation, headless self-test |

## Tuning the feel

Every number that defines how it plays lives at the top of `src/part03_world.h`:

```cpp
static const float HEAD_SPEED   = 185.0f;   // px/s cruise
static const float BOOST_SPEED  = 320.0f;   // px/s while boosting  (~1.73x)
static const float TURN_RATE    = 4.20f;    // rad/s max steer
static const float BOOST_DRAIN  = 9.0f;     // mass burned per second
static const float BASE_RADIUS  = 5.6f;     // head radius at mass 0
static const float RADIUS_GROW  = 0.94f;    // radius per mass unit
static const float MASS_MIN     = 8.0f;     // you cannot shrink below this
static const int   MAX_SNAKES   = 14;       // 1 player + 13 bots
static const float WORLD_R      = 2600.0f;  // circular arena radius
```

The defaults were chosen against the reference implementations (see Credits) -
notably `HEAD_SPEED = 185` and `TURN_RATE = 4.125`, which come straight from a
C++ slither.io client's constants.

## Headless self-test

The exe can render a frame and report simulation state with no window, which is how
the gameplay was verified:

```
Snake.exe --shot out.bmp <seconds> <action>
```

| action | scenario |
|---|---|
| 0 | idle, no input |
| 1 | fly toward the nearest food |
| 2 | chase food while boosting |
| 3 | manual spin (hold right) |
| 4 | title screen |
| 5 | force a death, show the death screen |
| 6 | measured growth run on a controlled food lane |
| 7 | same, no boost (baseline) |
| 8 | measured boost run (mass must fall, orbs must rise) |
| 9 | frozen, no steering |
| 10 | drive into a parked 40-mass bot (must die, must scatter food) |

Extra switches (used for the rendering work above):

| switch | effect |
|---|---|
| `--play` | skip the title screen and open straight into a live match |
| `--flick N` | run the real window loop for N frames auditing how many were black |

It writes the BMP plus a one-line summary to `snake_selftest.txt`:

```
wrote out.bmp  t=25.0s  state=1  mass=90  rank=2/14  kills=3  bodies=14  orbs=2200(+2200)
```

Sample verified runs:

| action | result |
|---|---|
| 10, 2 s | `state=2` (died on impact), orbs `10 -> 76 (+67)` from the 40-mass bot |
| 8, 3 s  | mass `12 -> 8`, orbs `9 -> 63` - boost burned mass and vented it as food |
| 6, 4 s  | mass `12 -> 23` - steady growth from touching food |
| 2, 20 s | mass `93`, `kills=2` - a full match arc |
| 1, 60 s | survives 60 s, orb field saturates cleanly at its cap of 2200 |

## Credits

The *gameplay rules* were reverse-engineered from public slither.io-family
implementations, which is exactly the "copy what works" brief:

- **knagaitsev/slither.io-clone** (Phaser/JS) - the head-path body model, the
  shortest-arc mouse steering, the boost = 1.54x speed rule, and the
  "destroyed snake scatters its path as food" mechanic.
- **ivan-matveev/slithercc** (C++/SDL2) - concrete constants: `snake_speed 185`,
  `snake_angular_speed 4.125`, `game_radius 21600`, `snake_max_part_count 411`.

No code was copied verbatim; the mechanics were reimplemented from scratch in
plain Win32/GDI. All rendering is procedural, so there are no third-party art assets.
