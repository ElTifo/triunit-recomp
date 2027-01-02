<p align="center">
  <img src="docs/assets/brand/triunit-logo.webp" alt="TriUnit Recomp" width="640">
</p>

<p align="center">
  <strong>Static recompilation of 1990s TMS34010 arcade boards into native C++ for Windows, Linux and macOS.</strong><br>
  Y-Unit · T-Unit · Wolf Unit, with their sound hardware. No emulator. No game files.
</p>

<p align="center">
  <a href="LICENSE"><img alt="License: BSD-3-Clause" src="https://img.shields.io/badge/license-BSD--3--Clause-e53935?style=flat-square"></a>
  <img alt="Platform: Windows 10/11 x64, Linux x64, macOS" src="https://img.shields.io/badge/platform-Windows%20%7C%20Linux%20%7C%20macOS-e53935?style=flat-square">
  <img alt="Graphics: DirectX 12 on Windows, SDL_GPU on Linux and macOS" src="https://img.shields.io/badge/GPU-DirectX%2012%20%7C%20SDL__GPU-e53935?style=flat-square">
  <img alt="Language: C++ (g++ or clang)" src="https://img.shields.io/badge/C%2B%2B-g%2B%2B%20%7C%20clang-e53935?style=flat-square&logo=cplusplus&logoColor=white">
  <img alt="Python 3.12+" src="https://img.shields.io/badge/python-3.12%2B-e53935?style=flat-square&logo=python&logoColor=white">
</p>

<p align="center">
  <a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
</p>

<p align="center">
  <a href="#whats-new">What's new</a> ·
  <a href="#features">Features</a> ·
  <a href="#quick-start">Quick start</a> ·
  <a href="#compatibility">Compatibility</a> ·
  <a href="#the-app-triunitexe">The app</a> ·
  <a href="#build-a-game-from-the-command-line">Command line</a> ·
  <a href="#recomplauncher">RecompLauncher</a> ·
  <a href="#roadmap">Roadmap</a> ·
  <a href="#legal-notice">Legal</a>
</p>

<p align="center">
  <img src="docs/assets/brand/triunit-cabinets.webp" alt="Three arcade cabinets on a red neon grid" width="100%">
</p>

## Overview

TriUnit Recomp is a set of tools that turns the program of a 1990s arcade
board into native C++ for Windows, Linux and macOS. It covers three board
families built on the **TMS34010** graphics processor (Y-Unit, T-Unit and Wolf
Unit), with their sound hardware (**ADSP-2105 DCS**, **6809** sound board,
**YM2151**, **OKI ADPCM**).

Three games are ready to build and play from your own ROM files, each in two
editions: **Arcade Original**, the board's own picture and sound, and
**Remastered**, with arenas painted by your graphics card, widescreen, 8x
fighters, HDR and a studio master of the sound. The rules, the timing and the
voices are the arcade's in both.

| | |
|---|---|
| 🎨 **30 painted arenas** | Every arena of the table below is drawn by the graphics card at your screen's own resolution, with its own light, shadows, reflections and weather, in 4:3 and widescreen. |
| 🪨 **New select screens** | Carved stone by torchlight, bronze medals on a stone wall, marble and steel: one for each game, with the arcade's choices, timing and buttons. |
| 🥋 **Hi-Res Art** | Fighters at eight times the arcade's size, made on your machine from the poses you play and held to the arcade's own pixels. |
| 🖥️ **Modern display** | Widescreen 16:9 drawn by the game itself, HDR with glowing light, VRR, high refresh, CRT presets, ScaleFX, CAS, SMAA and a TV frame. |
| 🔊 **Two kinds of sound** | The board's sound as the arcade plays it, or the same sound mastered in stereo, in real time. |
| 🎮 **Made to be played** | Save states, pause, run-ahead (one frame less input lag), training mode with the game's own hit boxes, arcade sticks, your own music. |
| ⚙️ **Native, not emulated** | Each game's program becomes C++ compiled on your machine into an executable for your system. The board's hardware is modelled in the project's own C++. |
| 🔒 **Local and verifiable** | The games are built on your machine, every ROM file is checked against a manifest, and the output is checked against pinned digests. |

> [!IMPORTANT]
> The repository contains **only tools**: decoders, generators, hardware models
> and a launcher. It contains **no game files**. The game's C++ is generated on
> your machine, from ROM files you own, by a static recompilation done locally
> from your ROM.

## What's new

**[v0.53.0](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.53.0), the latest release**

In **MK1 Remastered**, the tower, versus screen, biographies and endings share
the character select screen's stone finish. Thin bronze edges frame the original
photos, with a different highlight for each fighter's ending.

The standalone launcher can now [install stable updates](#update-a-standalone-release)
on Windows, Linux and macOS. If you have v0.52.0 or earlier, install this release
manually once to enable the updater.

Choose **Update** on the Build page for each game you already have installed.

**Earlier releases**

| Release | Highlights |
|---------|------------|
| [**v0.52.0**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.52.0) | Palace lighting, widescreen guards and secret fighter mirror matches in MK1 Remastered. Improved setup detection in RecompLauncher. |
| [**v0.51.1**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.51.1) | Both playable secret characters keep their costume colors in all three Test Your Might challenges. |
| [**v0.51.0**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.51.0) | Two playable secret characters in MK1 Remastered, portable Windows setup, direct launch, widescreen with arcade arenas and custom music tools. |
| [**v0.50.0**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.50.0) | Improved facial detail and arena lighting in all three Remastered games, with thunder timed to lightning. |
| [**v0.49.1**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.49.1) | Fixed a rare crash in Mortal Kombat II when the screen cleared just after a sound command. |
| [**v0.49.0**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.49.0) | Hi-Res Art reuses mirrored poses, keeps fighters whole at the edges of widescreen and tracks progress separately for each game. |
| [**v0.48.0**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.48.0) | The painted arenas of the three games drawn again, clean and sharper, and the Hidden Portal painted: 30 in all. Fighters lit by the arena, with smoother outlines and a shadow; what they throw is smooth too. |
| [**v0.47.0**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.47.0) | Hi-Res Art about five times faster on Windows, with a page of its own. A much lighter app, which never closes a game. Options without effect say so on their row. |
| [**v0.46.0**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.46.0) | A painted select screen in Mortal Kombat 3. A pause key in the three games. Mortal Kombat's sound board down to its filters. Noob's Dorfen and the Balcony painted. Save states of Mortal Kombat made before it do not load. |
| [**v0.45.0**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.45.0) | All ten arenas of Mortal Kombat II and all eleven of Mortal Kombat 3 drawn by the graphics card; five of Mortal Kombat drawn again. A painted select screen in Mortal Kombat II. Wet blood lit by each arena. Run-ahead costs less and stays on. Smoother fights in Mortal Kombat 3, fewer sound gaps, and no more cut across the screen with VRR. |
| [**v0.44.0**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.44.0) | Mortal Kombat's select screen carved in stone and its first arenas painted by the graphics card. Steadier motion at high refresh rates. The painting adapts to weaker graphics cards. |
| [**v0.43.0**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.43.0) | The games open faster on Windows from the second start on (Mortal Kombat II and 3: from about 6 s to 0.7 s, measured here), with a loading screen. |
| [**v0.39.0**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.39.0) to [**v0.42.0**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.42.0) | The first new looks for the arenas of the three games, the base of today's painted ones. Fewer stutters in widescreen and with the fighters at 8x. |
| [**v0.38.0**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.38.0) | macOS and Linux get the filters, the CRT presets, the TV frame and the Remastered pictures. On the Mac also HDR (EDR), Hi-Res Art with Core ML and a CoreAudio output. |
| [**v0.37.0**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.37.0), [**v0.37.1**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.37.1) | Mortal Kombat II builds about four times faster. The arcade adjustments open before the first start. The games' settings appear in RecompLauncher. |
| [**v0.35.0**](https://github.com/macielrecomp/triunit-recomp/releases/tag/v0.35.0) | Linux and macOS versions, and a self-check of every compiled game at the end of its setup. |

Every release, with its fixes and known issues:
[Releases](https://github.com/macielrecomp/triunit-recomp/releases).

## Features

### What each game has

| | Mortal Kombat | Mortal Kombat II | Mortal Kombat 3 |
|---|:---:|:---:|:---:|
| Arcade Original and Remastered editions | ✅ | ✅ | ✅ |
| Arenas painted by the graphics card (Remastered) | 7 | 10 | 13 |
| Painted select screen (Remastered) | ✅ | ✅ | ✅ |
| Hi-Res Art: fighters at 8x (Remastered, optional) | ✅ | ✅ | ✅ |
| HUD and text at 8x (Remastered) | ✅ | ✅ | ✅ |
| Widescreen 16:9 (Remastered) | ✅ | ✅ | ✅ |
| Floor blood that stays, lit by the arena (Remastered) | ✅ | ✅ | ✅ |
| Studio sound in stereo (Remastered) | ✅ | ✅ | ✅ |
| HDR with glowing light | ✅ | ✅ | ✅ |
| Video filters, CRT presets, TV frame | ✅ | ✅ | ✅ |
| Save states, pause, run-ahead, training mode | ✅ | ✅ | ✅ |
| Arcade adjustments (difficulty, coinage, free play, reset high scores) | ✅ | ✅ | ✅ |
| Your own music (Remastered) | ✅ | ✅ | — |

### What each system has

| | Windows | macOS | Linux |
|---|:---:|:---:|:---:|
| The three games, both editions | ✅ | ✅ | ✅ |
| Remastered pictures, filters, CRT presets, TV frame | ✅ | ✅ | ✅ |
| Hi-Res Art | GPU (DirectML) | GPU (Core ML) | processor |
| High refresh, V-Sync | ✅ | ✅ | ✅ |
| HDR | HDR10 | EDR | — |
| VRR (G-Sync / FreeSync) | ✅ | — | — |
| Graphics | Direct3D 12 | Metal | Vulkan |

What was tested on each system: [Linux and macOS](#linux-and-macos).

### Painted arenas (Remastered)

The scenery is drawn again by the graphics card, at the resolution of your
screen, over the arena the game itself moves: the camera, the fighters, the
shadows and every event stay the arcade's. Skies move, water and wet floors
mirror the scene, torches and lava light what is around them, and in HDR their
light goes past paper white.

| Game | Arenas |
|------|--------|
| **Mortal Kombat** | Courtyard (at sunset, a crowd that claps) · Palace Gates (by moonlight) · Warrior Shrine (a full moon behind the statues) · The Pit (rain over the bridge) · Throne Room (red and gold by torchlight) · Goro's Lair (red eyes that blink in the tunnels and on the water) · Test Your Might |
| **Mortal Kombat II** | Dead Pool · Kombat Tomb · Wasteland · The Tower (torches before a cloudy night) · Living Forest (rain among great trunks) · Armory · The Portal (a blue vortex under the moon) · Kahn's Arena (at sunset) · The Pit II, with its stage fatality · Goro's Lair |
| **Mortal Kombat 3** | Subway · Street · Bank · Rooftop · Balcony · Bridge · Soul Chamber · Belltower · Temple (candles, stained glass on the floor) · Graveyard (under a full moon) · The Pit 3, with its fall · the Hidden Portal · Noob's Dorfen. The uppercuts that lead from one arena to another are painted too. |

- **It adapts to the graphics card.** When a card takes too long, the arena is
  painted at a lower internal resolution and goes back up when there is room.
  On a card too slow for the lowest one, and until an arena's shaders are
  ready, the arcade's scenery is shown, in widescreen too. The automatic
  switch requires ten consecutive seconds at the lowest resolution with
  at least 80% of measured frames over the game's 18.28 ms budget in each
  second. Pausing or recovering for a quarter second resets the count.
  A **GPU PERFORMANCE LIMIT** message appears for eight seconds when the
  switch happens. Arcade arenas stay on for the rest of that
  session. Your saved choice is unchanged. Shader loading and manually
  choosing **ARCADE** do not trigger the message.
- **Play in widescreen with arcade scenery.** In Remastered, open **GAME >
  DISPLAY & HDR**, set **SCREEN** to **WIDE** and **ARENAS** to **ARCADE**.
  The select screen and fighters keep their own settings. Rebuild older MK2
  and MK3 installations to keep the painted select screen. **REMASTERED**
  restores your previous arena choices, or enables all if the old mask was zero.
- **Each arena can be switched off.** `darkstages` under `[Video.Remastered]`
  in each game's `launcher.ini` holds one bit an arena, in the game's order:
  4095 is all of them (the default), 0 is the arcade's scenery. In Mortal
  Kombat 3, 4091 is all but the Bank, the third.

### Select screens, HUD and text (Remastered)

- **Select screens.** Mortal Kombat's is a cracked stone slab by torchlight;
  Mortal Kombat II's a stone wall with bronze medals and gold letters; Mortal
  Kombat 3's marble slabs in a steel frame. They show wherever the game asks
  for a fighter: the first match, the continue, and a second player joining in.
  The portraits take their Hi-Res Art pictures when these are ready.
- **HUD and text at 8x.** The fight's HUD and the text of the game's screens
  are drawn at 8x from the game's own letters and bars, in a refined style.

### Floor blood that stays (Remastered)

In the three games the blood splashes stay on the arena floor for the whole
fight, wet and lit by the arena, and are cleared when a new fight starts (in
Mortal Kombat 3 also when the fight moves to another arena). They dim with the
arena when it fades or darkens.

### Hi-Res Art: fighters at 8x (Remastered, optional)

In the Remastered edition the fighters can be drawn from pictures eight times
the arcade's size, made on your machine from the poses the game shows
(**HI-RES** under the cabinet on the Play page, or *GAME > Hi-Res Art > Fighters
at 8x*; off by default). Two image networks
enlarge each pose, its outline and the borders between its colours are smoothed
along their own course, and the result is held to the arcade's own pixels: every
colour stays within a set reach of the original's, and a small mark the smoothing
lost (an eye, a scar) gets the arcade's colour back. No shape and no detail is
invented. It is a presentation layer: the game's state, rules and timing do
not change. The networks run on the GPU through DirectML on Windows and Core ML
on macOS (Apple silicon), and on the processor on Linux, where a pose takes far
longer.

- **The game never runs a network.** A pose without a picture is smoothed by
  the game itself meanwhile and left in `fighters_8x/<game>/pending`. While no game is running,
  the app draws the pending poses in the background (0.12 to 0.16
  seconds a pose on the Windows GPU it was measured on, about 3.5 seconds on an Apple M4, far
  longer without a GPU); the game shows a
  pose at 8x from the next session on. The poses seen in the most frames of
  your sessions are drawn first, so what you play most turns 8x soonest, and
  the queue starts with the game selected in the app. A pose the game showed
  in fewer than 3 frames, over all your sessions, is not drawn until it is
  seen more. A fighter facing left and right is one pose, and one the edge of
  the screen cuts is drawn only if it stays there for a second.
- **The work is paused, never lost.** Starting a game or closing the app
  pauses it, and the app takes it up again when it opens. *GAME >
  Hi-Res Art* shows, for that game alone, the poses built and left and the time
  estimated; 100% and READY mean that nothing you have played is left to build; its **PAUSE** button stops the drawing until you
  press **RESUME**, even across app sessions. A game's **HI-RES** is released
  when its first queue ends; new poses after that do not lock it again. Closing the app while poses are being
  drawn asks whether to finish them first: the app then waits minimized and
  closes by itself.
- **Disk and memory are bounded.** The pictures (about 200 KB a pose) grow
  while the disk has more than 10 GB free; below that no more are drawn and
  nothing is deleted. A game keeps at most 512 MB of pictures in memory.
- **It needs files that are not part of this project.** **PREPARE HI-RES ART**
  on *GAME > Hi-Res Art* (or, in a terminal,
  `python tools/setup/setup.py --fighters-8x`) needs Python 3.12 or 3.13 (the
  tool's packages are fixed versions; with a newer Python installed, use
  `py -3.13` in the terminal): it lists what it will fetch
  and, only after you press **CONFIRM** (in the terminal, type `YES`), puts the Python packages of the tool (from
  PyPI) in an environment of its own, `fighters_8x/python`, and fetches the
  two Real-ESRGAN weight files from their author's release pages, kept only if
  their SHA-256 is the expected one. See
  [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md). The folder
  `fighters_8x/` stays on your machine.

### Widescreen 16:9 (Remastered)

Mortal Kombat, Mortal Kombat II and Mortal Kombat 3 can fill a 16:9 screen
(**WIDE** under the cabinet on the Play page, or *GAME > Display & HDR > Screen:
Wide*, Remastered edition; off by default,
which keeps the arcade's 4:3).

On a screen that is not 16:9 the picture keeps its shape and is centred. A
television driven at 4096×2160 instead of its 3840×2160 shows a black strip on
each side: choose 3840×2160 in Windows, or pick *Screen: Stretch*, which
stretches the picture over the whole screen (the launcher has the same choice in
*Settings > General > Launcher window: Stretched*). The Phosphor preset
keeps its whole-line raster and is not stretched.

- **Drawn by the game itself.** The picture gains 67 columns on each side,
  filled with what the game draws there: scenery, fighters, projectiles and
  blood, each layer with its own parallax. Nothing is stretched, mirrored or
  repeated (the soft sides below apart), and the pixel's shape does not change.
- **The game does not change.** Frames, RAM, cycles and audio are identical
  with widescreen on and off. With the arcade's scenery, the 400 centre columns
  are the arcade's picture away from an arena's ends.
- **Full to the edges.** At an arena's end the wide picture stops with the
  arena's art, so the sides stay full; far backdrops stop at their own ends.
  In Mortal Kombat 3 a far backdrop the size of the 4:3 screen (a skyline, a
  sky) goes on to the edges: its own picture mirrored about its end, shown
  sharp, pixel by pixel, and dimmed toward the screen's edge.

<details>
<summary><strong>How each part of the picture reaches the edges</strong></summary>

- **Narrow layers go on to the edges.** A far layer whose art is narrower than
  the wide picture (a sky, a wall) has each of its lines continued to the
  screen's edge in the line's own colours, under whatever passes in front of
  it. Bars on a plane that stands still (the subway's rails in Mortal Kombat 3)
  go on to the edge too.
- **Far planes move at an even pace.** Each far plane scrolls steadily from
  one wall of the arena to the other: at a wall the wide picture is the
  arcade's picture at that wall with more arena beside it, and no plane stops
  early or runs out of art on the way. Since v0.20.0 in Mortal Kombat 3 too:
  the wall behind the fighters no longer slows to a stop near an arena's end
  while the floor goes on, so the floor does not seem to slide against it.
- **Backdrops fixed to the screen keep their edge (Mortal Kombat).** A far
  picture the arcade never scrolls and that starts at one edge of its screen
  (the Courtyard's mountain, and since v0.19.1 the mountain under the bridge
  over the pit) starts at the same edge of the wide picture.
- **The floor stays under the fighters (Mortal Kombat II).** At an arena's end
  the floor, its stains and the fighters' shadows keep their place under the
  wide picture.
- **Flying objects cross the whole picture (Mortal Kombat II).** Objects that
  fly across a far plane (the dragons of the red-sky arena) go from one edge of
  the wide picture to the other, instead of appearing or stopping inside it.
- **The ring of clouds (Mortal Kombat).** The clouds over the pit go around in
  the sides too: none pops up or vanishes there.
- **The sky stays the sky.** Where an arena's sky is the page's own background,
  it goes on into the sides whatever happens on screen: diagonal jumps from
  wall to wall, the life bars, a roof.
- **Fast scrolling.** Scenery that enters the arcade's screen is shown at once,
  without the short gap the arcade leaves at the edge of its 4:3 picture.
- **Menus.** Screens without an arena (menus, story and biography pictures, the
  power-on screen) get soft sides in the colour of the picture's own edge. The
  painted select screens fill the whole picture.
- **Scenery the game moves by hand (Mortal Kombat 3).** The passage from one
  arena to the next after an uppercut, and a stage finishing move that scrolls
  the arena away, are built by the game for its 4:3 screen only. With the
  arcade's scenery those moments get the same soft sides: no black block, no
  leftover piece of art.
- **The match's end.** The picture stays where the fight ended while the next
  screen is drawn over it, also at an arena's end. Mortal Kombat's continue
  screen keeps the fight's last picture; Mortal Kombat II's is centred.
- **A scene the game cuts short.** When the game ends a scene before its
  picture is complete (the end of a demonstration shot in Mortal Kombat II),
  the sides go with it: no leftover art beside the next picture.

</details>

How it works, its rules and its tests: [`docs/WIDESCREEN.md`](docs/WIDESCREEN.md).

### HDR and glowing light

- **HDR10 on Windows**, when Windows HDR is on (paper white and peak from
  Windows or set by hand; highlight expansion in Remastered only).
- **EDR on macOS**, when High Dynamic Range is on for the display (*System
  Settings > Displays*): paper white is the system's SDR white and the peak
  the display's headroom at the moment, so they follow the brightness.
- **Glowing light (ARCADE colour, both editions).** Glowing parts of the
  scenery and the projectiles (fireballs, ice, rings, lasers, energy blades,
  explosions) rise above paper white.

### Video filters and scaling

| Area | Options |
|------|---------|
| Scaling | Fit 4:3 or integer scaling (auto, 2x, 3x, 4x, integer lines) |
| Upscaling | Sharp pixels, bilinear, sharp bilinear, bicubic |
| CRT presets | BVM 1080p, BVM 4K, BVM soft, CRT energy, PVM soft, CRT phosphor |
| Post-processing | ScaleFX edge reconstruction (adjustable strength), CAS adaptive sharpening, SMAA 1x, bilateral filter |
| Color | Arcade (the default: the arcade monitor's curve; wider colour in HDR), original, warm; brightness |
| Frame | A TV frame drawn in code (brushed-metal speaker panels with red neon trims), or your own PNG in `custom_bezel/<mk1\|mk2\|mk3>/bezel.png` (transparent where the screen is; the game fills the largest 4:3 area inside it) |

### Display

- **V-Sync**, **VRR** (G-Sync / FreeSync, on Windows) or immediate
  presentation.
- **High refresh** shows the original frames at the desktop refresh rate (no
  frame interpolation).
- Fullscreen or window per edition; <kbd>Alt</kbd>+<kbd>Enter</kbd> switches.
- **Screen** per game: the TV frame, plain 4:3 or
  [widescreen 16:9](#widescreen-169-remastered), also stretched over a screen
  of another shape.
- The arcade runs at its own **54.7069** frames per second.
- The game draws in the monitor's own pixels under Windows display scaling.
- **Fast start on Windows.** From the second start on, the games open from
  their stored shaders, with a loading screen until the first picture.

### Controls

- Per-player keyboard keys and controller buttons for every action
  (*Settings > Controls*, shared by all games).
- On Windows, XInput pads and DirectInput / HID arcade sticks (Raw Input); on
  Linux and macOS, the controllers SDL3 recognizes as gamepads.
- Opposite directions held together (SOCD) are neutral, as on an arcade lever,
  or last input wins.

| Default | Player 1 | Player 2 | Controller |
|---------|----------|----------|------------|
| Move | Arrows | <kbd>I</kbd> <kbd>K</kbd> <kbd>J</kbd> <kbd>L</kbd> | D-pad or left stick |
| High punch / low punch | <kbd>A</kbd> / <kbd>Z</kbd> | <kbd>F</kbd> / <kbd>V</kbd> | <kbd>X</kbd> / <kbd>A</kbd> |
| High kick / low kick | <kbd>D</kbd> / <kbd>X</kbd> | <kbd>H</kbd> / <kbd>B</kbd> | <kbd>Y</kbd> / <kbd>B</kbd> |
| Block | <kbd>S</kbd> | <kbd>G</kbd> | <kbd>RB</kbd> / <kbd>RT</kbd> |
| Run (Mortal Kombat 3) | <kbd>C</kbd> | <kbd>N</kbd> | <kbd>LB</kbd> / <kbd>LT</kbd> |
| Coin / Start | <kbd>5</kbd> / <kbd>1</kbd> | <kbd>6</kbd> / <kbd>2</kbd> | Back / Start |
| Pause | <kbd>P</kbd> | <kbd>P</kbd> | Right stick pressed in |

<kbd>F5</kbd> saves the state, <kbd>F7</kbd> loads it, and <kbd>Esc</kbd>
closes the game.

- **Pause (all three games).** The game stops between two of its frames:
  nothing moves, is lost or is read until you press the key again. The
  <kbd>Pause</kbd> key of the keyboard always works too. When a
  player's action uses the pause's key or button, the action wins.
- **Run-ahead (off by default, all three games).** *Settings > Controls >
  Run-ahead: 1 frame* shows the frame after the current one, run from an
  in-memory state with the same inputs: one frame less input lag than the
  arcade. While the controls do not change, that frame is the real next one
  and is kept; when they do, it is undone and run again, at about twice the
  CPU for that frame. The game itself, its audio and its CMOS are the same as
  without it; when a frame does not fit (the audio queue starts to drain), it
  turns itself off for that session (`"run_ahead":"stopped"` in the session
  log).
- **Training mode (off by default, all three games).** *Settings > Controls >
  Training mode* draws over the image each player's input history (direction,
  buttons, frames held) and the boxes the game itself tests: each fighter's
  body box, built by the game's own strike-check rule, in blue, and every
  attack box the strike check tests, in red. The overlay only reads the
  game's memory and registers; the game runs exactly as without it.

### Audio

- The board's own sound program, recompiled like the game.
- **Arcade Original** plays the board's sound in mono. In Mortal Kombat it goes
  through a model of the sound board's own filters and mixer, from the
  schematic's parts.
- **Remastered** plays the same sound through a
  [studio master in stereo](#studio-sound-remastered).
- In Mortal Kombat and Mortal Kombat II, Remastered can play
  [your own music](#your-own-music-custom_audio); a missing slot falls back to
  the arcade's music.
- Adjustable audio queue and per-game software volume. Balanced holds 60 ms
  of sound ahead and returns to the longer reserve for the rest of the session
  after an audio dropout; safe holds 140 ms.

### Studio sound (Remastered)

The sound boards of these games play in mono, and the DCS board of Mortal
Kombat II and Mortal Kombat 3 has no treble above about 9 to 11 kHz. In
Remastered, the board's mix goes through a mastering chain that runs inside
the game, in real time:

| Step | What it does |
|------|--------------|
| Reconstruction | Each source is brought to 48 kHz by a windowed sinc instead of the reference kernel, which loses treble and leaves images. |
| Noise gate (DCS) | Lowers the sound board's own noise floor between sounds. |
| Rebuilt treble (DCS) | Fills the band above the sound board's limit, up to 20 kHz, from the band just below it. |
| Equalizer | More bass and presence, a little less of the low mids. |
| Stereo width | Opens the mono mix to the sides; summed back to mono, the widening cancels. |
| Short room | A small room behind the sound, low in the mix. |
| Bus compression | Light 2:1 compression that follows the level of the programme. |

- It is the sound your ROM produces: no sample, voice or music is replaced or
  generated, and the timing of every sound is the arcade's.
- Mortal Kombat's FM music already reaches 20 kHz, so it gets no gate and no
  rebuilt treble, and a milder equalizer.
- In Mortal Kombat 3 the board mixes music, voices and effects before the
  output, so the chain takes the whole mix.
- The chain adds about 12 ms to the sound of Mortal Kombat II and Mortal
  Kombat 3 and under 1 ms to Mortal Kombat's.
- Its state is part of the [save states](#arcade-adjustments-progress-and-save-states).
- Arcade Original does not go through it.

### Arcade adjustments, progress and save states

- **Arcade adjustments (all three games).** Computer difficulty, the game's own
  coinage presets (58 in Mortal Kombat and Mortal Kombat II, 61 in Mortal
  Kombat 3), free play, and the cabinet's blood and violence DIP switches,
  written to the game's own CMOS as its operator menu writes them, and Reset
  high scores through the game's own routine. The adjustments open as soon as
  the game is built, before its first start.
- **Saved progress.** Each game keeps its own CMOS profile (settings and high
  scores) between sessions, as the cabinet does.
- **Save states (all three games, both editions).** <kbd>F5</kbd> saves the
  whole machine and <kbd>F7</kbd> loads it, in memory and in
  `saves/<game>/<program SHA-256>/`, one slot per edition; loading also brings
  back the CMOS of that moment. A Remastered state of Mortal Kombat or Mortal
  Kombat II keeps its video layers and music mix, and loads only with the same
  music files in `custom_audio/<game>/`.
- **Progress is written to the CMOS profile** only after a session the game
  window showed (D3D12 on Windows, SDL_GPU on Linux and macOS) and that ended
  at no translation frontier, in all three games;
  otherwise the profile keeps its previous image.

### Native C++ games

Each game's program becomes C++ generated from your own ROM and compiled into
an executable for your system on your machine. The board's hardware (TMS34010
video, DCS ADSP-2105 / 6809 sound, CMOS, inputs) is modelled in the project's
own C++. No emulator runs the game.

The arcade shows a frame every 18.3 ms, and the work of each one has to fit in
that time, with the Remastered layers on top of the game itself:

- **The sound DSP's idle wait is skipped exactly (Mortal Kombat II, Mortal
  Kombat 3)**, with its clocks and counts as if every instruction had run.
- **Interrupts and the sound CPU's pauses leave the generated code by a plain
  return (Mortal Kombat)**, not by a C++ exception hundreds of times a frame.
- **Colours come from tables**, and the page clear and the wide frame are
  handled in runs instead of pixel by pixel.
- **These changes keep the game the same:** the frames and the sound samples
  were compared with the ones from before.

Finished frames are prepared apart from the one being shown, which keeps the
motion steady at high refresh rates.

## Editions

The app (`triunit.exe`; `triunit` on Linux and macOS) offers the games whose
setup has finished (a record in `generated/<game>/<sha256>/setup.json`), and
accepts a game executable only by the SHA-256 that record holds. Each game has
two modes:

| | Arcade Original | Remastered |
|---|---|---|
| Image | The arcade's image; video filters stay optional | Painted arenas and select screen, HUD and text at 8x, widescreen 16:9, Hi-Res Art, floor blood that stays |
| Audio | The board's audio as the arcade produces it, in mono; never reads `custom_audio/` | The same sound mastered in stereo; optional music supplied by you in Mortal Kombat and Mortal Kombat II |
| Both | Video filters, CRT presets, TV frame, HDR, VRR, high refresh, save states, pause, run-ahead, training mode | The same |
| Rules, timing, voices, effects | Arcade | Same as Arcade Original |

`python tools/launcher/build.py` builds the app by hand (`--if-stale` skips an
up-to-date build).

## Quick start

<img src="docs/assets/brand/triunit-icon.webp" alt="TriUnit Recomp icon" width="120" align="right">

1. Double-click **`TriUnit Setup.cmd`** or open the release's **`triunit.exe`**.
   Choose **Build > Install tools** if Python or the compiler is missing.
   From a Windows source checkout, the script checks for 64-bit Python 3.12+
   and MinGW-w64 g++. It asks separately before installing each missing tool
   locally, then builds the launcher if needed. Decline to stop setup.
2. **Legal**: read the notice and confirm that you own the original board / ROM
   files and obtained them legally. Verify and Build stay disabled until then.
3. **ROM Setup**: choose the folder with the ROM files of each game (or one
   folder for all) and press **Verify**. Every file is checked against the
   manifest; the report lists each file with its result.
4. **Build**: press **Build** (or **Build all**). The page shows the current
   step, the compiled units, the elapsed time and the time of the last run, and
   ends with *Ready to play* or with the step that failed, what went wrong in
   plain words and what to do next. **Copy report** copies a short summary
   (versions, step, error and the end of the log, with your user folder hidden)
   to paste in an issue.
5. **Play**: choose a cabinet, switch between Arcade Original and Remastered,
   and press **PLAY**.

> [!NOTE]
> Verify and Build work offline once the tools are available. Portable tools
> and Hi-Res Art have separate download confirmations. Setup files stay on
> your machine in `roms/`, `generated/`, `build/` and `logs/`, all ignored by Git.

On **Linux and macOS**, unpack the release and start the app with `./triunit`
from that folder (or install it with [RecompLauncher](#recomplauncher)). The
steps are the same. See [Linux and macOS](#linux-and-macos) first.

### Update a standalone release

On Windows, Linux and macOS, TriUnit checks GitHub for stable releases at
startup. The first time an update is available, choose **Yes** to install it
and enable future automatic updates. **No** keeps notifications on and leaves
your current version running.

On **Build**, the update button cycles through automatic installation,
notifications only and off. You can also check manually and select the version
to install. Keep TriUnit open during installation. It verifies the new launcher
and restarts automatically. Use **Build all** to rebuild any outdated games
locally from your ROMs.

This requires Python 3.12+ and a standalone release with `triunit-release.json`.
For v0.52.0 and earlier, install the first release with this feature manually.
RecompLauncher manages its own updates. No check runs under `RECOMPLAUNCHER=1`.

The updater checks the download against GitHub's SHA-256 and checks the files
against the package manifest. It leaves your ROMs, generated games, saves,
settings and custom audio in place. If distributed program files have changed
locally, the update stops. See `logs/release.log` for errors. Windows keeps
the running launcher as a backup until the next update.

## Requirements

### Windows

| Component | Requirement |
|-----------|-------------|
| OS | Windows 10 or 11, 64-bit |
| GPU | DirectX 12 |
| Compiler | MinGW-w64 g++ for 64-bit Windows. Use **Install tools** or install [MSYS2](https://www.msys2.org/) and run `pacman -S mingw-w64-x86_64-gcc` in its terminal. The reference build uses **16.1.0** at `C:/msys64/mingw64/bin/g++.exe`. Other versions can build games too. |
| Python | 3.12 or later. Use **Install tools** or your own Python (reference version **3.13.2**). The setup uses only the standard library. |
| Compiler cache (optional) | `pacman -S mingw-w64-x86_64-ccache` in MSYS2. With it, building again after an update recompiles only what changed (cache in `build/native/compiler-cache`, at most 2 GB). |

**Build > Install tools** asks before downloading the missing tools. It uses
[Python 3.14.11](https://www.python.org/downloads/release/python-31411/) and
[WinLibs GCC 16.1.0](https://github.com/brechtsanders/winlibs_mingw/releases/tag/16.1.0posix-14.0.0-ucrt-r4)
for x64, verifies both ZIPs by SHA-256 and keeps them unpacked under
`build/native/portable/`. Allow up to 300 MB of downloads and 2 GB of free
space. No administrator account or system PATH changes are needed. Keep
the launcher open. See `logs/portable.log` for progress and errors.
Hi-Res Art still needs a separate Python 3.12 or 3.13 with support for venv.

Some MinGW linkers split their installation path at spaces. TriUnit uses
the short Windows directory name when available. If your drive has short
names (8.3) disabled, choose a folder without spaces for the compiler or,
for portable tools, unpack the release into a folder such as `D:\TriUnit`.

**Build > Locate MSYS2** selects the root containing `mingw64` or `ucrt64`
for this session, even on another drive. To keep that choice, set
`TRIUNIT_MSYS2` to the root. The search checks `TRIUNIT_CXX` (full path to
`g++.exe`) first, then your selected root, `C:/msys64`, PATH, registered
MSYS2 installations and the portable compiler. The target must be
`x86_64-w64-mingw32`. The launcher checks Python on PATH, the py launcher,
registered Python installations and finally the portable Python. Use
**Check requirements** after changing your installation.

Build time: the setup compiles on every core it has memory for, heaviest units
first, and a game whose inputs did not change is not compiled again (its last
build is reused).

### Linux and macOS

Release assets: `TriUnit-Recomp-<version>-Linux-x64.tar.gz` and
`TriUnit-Recomp-<version>-macOS-arm64.zip`. Each carries the app (`triunit`)
and the SDL3 library the games are compiled against, so SDL3 does not have to
be installed.

| Component | Linux x64 | macOS (Apple silicon) |
|-----------|-----------|-----------------------|
| OS | A 64-bit distribution with glibc 2.35 or later (Ubuntu 22.04 or later) | macOS 11 or later |
| Compiler | g++ 13 or later (`sudo apt install g++`, `sudo dnf install gcc-c++`, `sudo pacman -S gcc`) or clang 17 or later. Tested: g++ **13.3.0** (clang 18.1.3 gives the same results) | Apple clang from the Xcode command line tools: `xcode-select --install` |
| Python | `python3` 3.12 or later on `PATH` (`sudo apt install python3`, `sudo dnf install python3`, `sudo pacman -S python`) | 3.12 or later from python.org or Homebrew (`brew install python`); the `python3` that comes with macOS is too old |
| Compiler cache (optional) | `ccache` on `PATH` | `brew install ccache` |

The compiler is `TRIUNIT_CXX` when it is set, then `g++` and `clang++` on
`PATH` (on macOS also the Xcode `clang++`). A version other than the tested one
works and is reported as not tested.

The setup checks each compiled game as on Windows (the
[self-check](#build-a-game-from-the-command-line), step 7).

The game window (SDL_GPU: Metal on macOS, Vulkan on Linux) draws the picture
from the same shaders as the Windows one: the painted arenas and select
screens, the filters, the TV frame, the HUD and text at 8x, Hi-Res Art and your
own TV frame picture, and on macOS HDR (EDR) with the glowing light. The
[table of systems](#what-each-system-has) shows the differences. A frame
picture that cannot be used leaves the frame drawn in code there, and the
game's log says why.

> [!NOTE]
> **Tested on a Mac** (Apple M4, macOS 27) with v0.38.0: the setup, the
> self-check and play of the three games, the filters, the Remastered pictures,
> Hi-Res Art and HDR. **Tested on Linux** in WSL (Ubuntu): the same digests as
> Windows, the setup from the release asset and the self-check of the three
> games. What came later, the painted arenas and select screens among it, is
> written for both; the releases are built and tested by the CI there, and were
> not yet seen in a game window. Logs and **Copy report** from Linux desktops
> and Macs are welcome in
> [issue #1](https://github.com/macielrecomp/triunit-recomp/issues/1).

**macOS Gatekeeper.** The app is not signed with an Apple Developer ID, so
macOS blocks it the first time. Either remove the quarantine from the unpacked
folder in Terminal:

```sh
xattr -dr com.apple.quarantine <the unpacked TriUnit-Recomp folder>
```

or open `triunit` once, then go to **System Settings → Privacy & Security** and
press **Open Anyway**. On macOS 15 or later, right-click → Open is not enough.
The games compiled on your Mac are not quarantined.

## Compatibility

| Game | Revision | Board | Setup | ROM manifest |
|------|----------|-------|:-----:|--------------|
| Mortal Kombat | 5.0 | T-Unit (ADPCM sound) | ✅ supported | [`tools/mk1/roms-l1.json`](tools/mk1/roms-l1.json) |
| Mortal Kombat II | L3.1 | T-Unit | ✅ supported | [`tools/mk2/roms-l31.json`](tools/mk2/roms-l31.json) |
| Mortal Kombat 3 | 2.1 | Wolf Unit | ✅ supported | [`tools/mk3/roms-21.json`](tools/mk3/roms-21.json) |

Each manifest lists the files of the revision with their size, CRC32, SHA-1
and SHA-256. A file is accepted by its content, whatever its name: the setup
takes the file under the manifest's name, or any file of the folder with the
same size and SHA-256 under another name (current MAME sets name the same
chips differently), or a member of `mk.zip`, `mk2.zip` or `mk3.zip` in that
folder (a split or merged set, as MAME uses it). Other revisions and files
that differ in a single byte are refused.
The digests that the generated output must reproduce are in
[`tools/acceptance/manifest.json`](tools/acceptance/manifest.json) and
[`tools/acceptance/generated.json`](tools/acceptance/generated.json).

## The app (`triunit.exe`)

One window, drawn entirely in code (no image files), the same on the three
systems, with keyboard, mouse and controller navigation (<kbd>PgUp</kbd> / <kbd>PgDn</kbd> or
<kbd>LB</kbd> / <kbd>RB</kbd> change pages):

| Page | What it does |
|------|--------------|
| **Overview** | The six setup steps, one card per game (revision, board, ROM folder, manifest and the digests it pins, Build), requirements found on this machine, output and receipt locations, launcher modes and custom audio. |
| **ROM Setup** | ROM folder per game, Verify, and the per-file verification report. |
| **Build** | One game at a time: progress, Cancel (ends the whole build), Open log (`logs/setup-<game>.log`), Open folder, Copy report (after a failure), Play. |
| **Play** | The cabinets, PLAY, and under each cabinet the edition it starts in (ORIGINAL ARCADE / REMASTERED) and shortcuts that save at once: HDR, VRR, WIDE, HI-RES and GAME. |
| **GAME** (gear under a cabinet, <kbd>G</kbd> or <kbd>Y</kbd>) | That game's settings in five sections: Picture, Display & HDR, Audio, Arcade and Hi-Res Art. Every change is saved as you make it; Restore defaults and Reset ranking ask to confirm. |
| **Settings** | The app's own settings: General (launcher window, frame rate, V-Sync, motion, menu music), Controls (shared by all games: keys, buttons, pause, run-ahead, training mode) and Support (logs). |
| **Legal** | The legal notice, the ROM ownership confirmation and links to `DISCLAIMER.md`, `THIRD_PARTY_NOTICES.md` and `LICENSE`. |

The app runs `tools/setup/setup.py` with the detected Python (`python3`
on Linux and macOS), one game at a time, and offers a game only when its setup finished on this machine.

### Launch one installed game

Use one command per shortcut or front-end entry. For a Windows shortcut,
quote the full path to the executable and put the arguments after the quote.

```text
"D:\My Games\TriUnit\triunit.exe" --play mk1
"D:\My Games\TriUnit\triunit.exe" --play mk2
"D:\My Games\TriUnit\triunit.exe" --play mk3
```

On Linux and macOS use `./triunit --play mk2`, for example. Close any open
launcher first. The command uses the saved edition and settings, waits for
the game and returns its exit code. Startup errors return 1 for an unavailable
game or invalid profile, 4 for invalid arguments and 6 for a launcher conflict.

## Build a game from the command line

```sh
python tools/setup/setup.py --game mk1 --roms <folder with your own ROM files>
python tools/setup/setup.py --game mk2 --roms <folder with your own ROM files>
python tools/setup/setup.py --game mk3 --roms <folder with your own ROM files>
```

On Linux and macOS, run `python3`.

```mermaid
flowchart LR
    A[Your ROM files] --> B[1 · Verify<br/>size, CRC32, SHA-1, SHA-256]
    B --> C[2 · Link or copy<br/>roms/&lt;game&gt;/]
    C --> D[3 · Compile<br/>TMS34010 decoder]
    D --> E[4 · Generate C++<br/>generated/&lt;game&gt;/&lt;sha256&gt;/]
    E --> F[5 · Compare with<br/>acceptance digests]
    F --> G[6 · Compile<br/>game executable]
    G --> H[7 · Self-check<br/>pinned digests]
    H --> I[8 · Install<br/>launcher package]
```

The setup:

1. verifies every file of the supported revision by size and checksums
   (including SHA-256) against the manifest, under any file name or inside
   the set's zip;
2. links or copies the verified files into `roms/<game>/`;
3. compiles the TMS34010 decoder from its BSD-3-Clause sources
   (`tools/setup/decoder.py`) into `generated/tools/`;
4. generates the game's C++ into `generated/<game>/<sha256>/`, where `<sha256>`
   identifies the program image;
5. compares the generated output with the acceptance digests;
6. compiles the game executable into the same folder;
7. runs a short, fixed stretch of the compiled game without a window and
   compares its picture and machine state (Mortal Kombat and Mortal Kombat 3
   also the sound, Mortal Kombat also the CMOS) with digests pinned in
   [`tools/acceptance/generated.json`](tools/acceptance/generated.json). The
   result (`self-check mk3: picture equal, …`) is in `logs/setup-<game>.log`;
   a difference stops the setup with an error, and **Copy report** carries it.
   On a Windows PC without an audio output device, Mortal Kombat's check is
   recorded as not run;
8. installs the launcher package of the game from that executable
   (`build/native/…/product`, local and ignored by Git); the player's saved
   profile is kept.

The receipt `setup.json` in the output folder keeps only identities, digests,
counts and timings. `roms/` and `generated/` are ignored by Git.

| Option | Effect |
|--------|--------|
| `--no-compile` | Stops after step 5. |
| `--verify-only` | Checks every ROM file on its own (missing, size, CRC32, SHA-1, SHA-256) and the program image, and leaves nothing written. |
| `--requirements` | (no `--game`) Reports the system and whether it is 64-bit, the Python version and path, the compiler found (path and version) against the validated one, and this system's install commands. |
| `--progress <file>` | Keeps a small JSON file at the current step, with the compiled-unit count during compilation; the launcher reads it. |

### Verify a release download

Use a trusted checkout that includes the `--verify` command. Keep that checkout active
and make the release tag available locally. The command was added after v0.52.0.
It rebuilds the archive and compares its SHA-256 with your download. For example,
on Windows with the v0.52.0 tag, MinGW-w64 GCC 16.1.0 and Git for Windows 2.48.1, run

```powershell
python tools/publish/package.py --verify v0.52.0 "$HOME\Downloads\TriUnit-Recomp-v0.52.0-Windows-x64.zip"
```

This runs the **local tag's build scripts** and only reads the downloaded file to hash it.
Use a tag you trust. A match confirms reproducibility in this environment. A different
toolchain can produce a different hash. Investigate any mismatch or antivirus warning
before running the package.

## RecompLauncher

A release carries `recomplauncher.json` next to `triunit.exe` (`triunit` on
Linux and macOS), so
[RecompLauncher](https://recomplauncher.com) can install TriUnit Recomp and
run its setup. The player picks the folder with their own ROM files and ticks
the same ROM ownership confirmation as the Legal page; the launcher then runs

```sh
triunit.exe --prepare --roms <folder with your own ROM files> --confirm-roms
./triunit --prepare --roms <folder with your own ROM files> --confirm-roms   # Linux and macOS
```

which opens no window, verifies every game against the folder, builds the
games it holds with the same setup queue as the app and prints
`progress <0..1> <text>` lines. Without `--confirm-roms` it runs only when the
confirmation was already given in the app. Play then opens the app as usual.
Started without arguments, the app behaves exactly as before.

| Exit code | Meaning |
|:---------:|---------|
| `0` | Built |
| `1` | A build failed (`logs/setup-<game>.log`) |
| `2` | No supported ROM set in the folder |
| `3` | Ownership not confirmed |
| `4` | The app could not start (keep it in its folder, next to `native`, `build` and `tools`) |
| `5` | Python 3.12 or later, or the compiler, not found |
| `6` | The app is open |

## Your own music (`custom_audio/`)

Remastered can play music files that you provide; nothing is included. Put them
in `custom_audio/<game>/` (see `custom_audio/<game>/README_AUDIO.txt`):

- WAV, PCM 16-bit, 48000 Hz, mono or stereo;
- one file per neutral slot, named `music-NN.wav`;
- optional `slots.json` for cuts, loops and gain;
- a slot that is missing or cannot be read falls back to the arcade's original
  music from your ROM.

**Identify a track.** Run Remastered, reach the scene and exit normally.
Look for `music_events` (last 64 requests with time, command and slot) and
`music_slots` (file and status) in the session report. For MK1, open
`summary.json` in the folder named by `logs/temporaria-8/ULTIMA-SESSAO.txt`.
For MK2, read `build/native/mk2-native-v1/product/logs/native-experiment-latest.log`.
See the [13 MK1 slots](custom_audio/mk1/README_AUDIO.txt) and
[8 MK2 slots](custom_audio/mk2/README_AUDIO.txt). MK3 mixes voices, effects
and music together and has no replacement slots.

**Check or import your files** from the project folder. The first command
lists missing, usable and rejected files. The second imports a local file
into an empty slot. For MP3, Ogg Vorbis or WAV needing conversion, install
FFmpeg on PATH or append `--ffmpeg "D:\Tools\ffmpeg.exe"`. A compatible WAV
can be copied directly. Existing files are preserved.

```text
python tools/setup/music.py mk1
python tools/setup/music.py mk2 --import music-02 "D:\My Music\track.ogg"
```

With portable Python, replace `python` with
`.\build\native\portable\python\python.exe`. Restart the game after changes.
Older builds need a rebuild to write the new session fields.

The launcher menu can play `custom_audio/launcher/menu.wav`; without it the
menu is silent.

## Method

The setup reads your ROM, decodes the program and emits C++ for it with the
project's generators. Hardware is modelled in the project's own C++. Nothing
generated is distributed: generated code stays in `generated/` on your machine,
and releases never contain generated code.

## Tests

```sh
python tools/quality/run.py fast
```

`fast` needs no GPU or installed game, but several of its cases read your ROM
files and the setup output: run the setup of the three games first.

On every push, the `platforms` workflow
([`.github/workflows/platforms.yml`](.github/workflows/platforms.yml)) runs
`fast` on Linux and macOS without ROM files (the cases that need a ROM or
Windows are listed as skipped), after fetching the pinned SDL3 and
`stb_truetype.h`. It also builds the release asset of each system with
`tools/publish/package.py` and starts it. The `audit` workflow runs
`tools/publish/audit.py`.

The widescreen acceptance tests (same game, exact centre away from an arena's
ends, no duplicated margin pixels, parallax, nothing black over the picture)
run with one command:

```sh
python tools/widescreen/acceptance.py
```

It also lists, as an advisory, the frames whose sides flash alone for one
frame while the arcade's columns do not.

## Reporting a problem

Open an [issue](https://github.com/macielrecomp/triunit-recomp/issues) with the
release you play (the asset's name, which names the system) and what you saw. Each session leaves a log
folder that shows where it ended; attach it, zipped:

| Game | Logs |
|------|------|
| Mortal Kombat | `logs/temporaria-8/sessao-*/` (the newest; `latest.json` names it) |
| Mortal Kombat II | `build/native/mk2-native-v1/product/logs/native-experiment-latest.log` |
| Mortal Kombat 3 | `logs/mk3-native/launcher-latest.log` |
| A build | `logs/setup-<game>.log` (or **Copy report** in the app) |

The paths are the same on Linux and macOS. The logs hold timings, the display
mode and, when a game stops on its own, the point of its program where it
stopped.

If Mortal Kombat II closes by itself, its log ends with the point where it stopped
(or an `mk2 crash` line) and the replay of the session (`MK2_REPLAY_V1` … `MK2_REPLAY_END`);
on Windows a crash also leaves `build/native/mk2-native-v1/product/logs/mk2-crash.dmp`.
Copy both before you start the game again: the next session replaces the log.

## Roadmap

| Planned | Status |
|---------|--------|
| **Ultimate Mortal Kombat 3** (Wolf Unit, rev 1.2) | Its cabinet is in the app, marked as coming soon. |
| **HDR and VRR on Linux, VRR on macOS** | In progress ([issue #1](https://github.com/macielrecomp/triunit-recomp/issues/1)). |

## Documentation

| Document | Topic |
|----------|-------|
| [`docs/CPP_QUALITY.md`](docs/CPP_QUALITY.md) | Test scope and other quality suites |
| [`docs/LAUNCHER_ARCHITECTURE.md`](docs/LAUNCHER_ARCHITECTURE.md) | Launcher internals |
| [`docs/WIDESCREEN.md`](docs/WIDESCREEN.md) | Widescreen 16:9: margins, arena ends, edge policy, debug mode, acceptance tests |
| [`CONTRIBUTING.md`](CONTRIBUTING.md) | How to contribute |
| [`SECURITY.md`](SECURITY.md) | Security and rights notices |

## Legal notice

> [!WARNING]
> TriUnit Recomp is an independent project, not affiliated with or endorsed by
> the owners of the games. It includes no game files. You need your own legally
> obtained ROM files. Read [DISCLAIMER.md](DISCLAIMER.md).

## License

BSD 3-Clause, see [LICENSE](LICENSE). Third-party components and their
licenses: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Contributions:
[CONTRIBUTING.md](CONTRIBUTING.md). Security and rights notices:
[SECURITY.md](SECURITY.md).
