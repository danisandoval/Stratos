# Stratos

Stratos is a native Windows version of **Sega Rally Championship** for the Sega Saturn, rebuilt for modern PCs: the
original game, field for field, with a high-resolution widescreen picture, a CRT mode and 60 Hz game logic.

### [Get the latest release here](https://github.com/danisandoval/Stratos/releases/latest)

### This repository and its releases contain no game data. You need your own copy of Sega Rally Championship (USA) to play.

### How Stratos was made

Stratos was built by its author with AI coding agents (Anthropic's Claude) working under strict, automated checks. The
game's SH-2 program was decompiled with Ghidra and hand-ported, function by function, to new C++. Every screen and
every race was compared, frame by frame and by memory, against the original game running in an emulator (Mednafen's
Saturn core in BizHawk), and every change went through an architecture review.

## Table of Contents

- [System Requirements](#system-requirements)
- [How to Install](#how-to-install)
- [Features](#features)
  - [Plug and Play](#plug-and-play)
  - [Settings Menu](#settings-menu)
  - [The Original Game, Exactly](#the-original-game-exactly)
  - [HD Version](#hd-version)
  - [CRT Version](#crt-version)
  - [60 Hz Game Logic](#60-hz-game-logic)
  - [Sound](#sound)
  - [Portable and Private](#portable-and-private)
  - [Updates](#updates)
- [Known Issues](#known-issues)
- [FAQ](#faq)
- [Building](#building)
- [Libraries Used and Special Thanks](#libraries-used-and-special-thanks)

## System Requirements

- **Operating system:** Windows 10 or 11, 64-bit.
- **Graphics:** a graphics card and driver with Direct3D 12 and Shader Model 6.5.
- **Game:** your Sega Rally Championship (USA) disc image as a `.chd` file.

Keep your graphics driver up to date: most startup problems come from old drivers.

## How to Install

1. Make a `.chd` image of your own Sega Rally Championship (USA) disc.
2. Download `Stratos-<version>-win64.zip` from the [releases](https://github.com/danisandoval/Stratos/releases/latest)
   and unzip it anywhere you can write to.
3. Put the `.chd` beside `stratos.exe`, or set its path as `disc = ...` under `[game]` in `stratos.ini`.
4. Start `stratos.exe`. Windows may warn that the program is not signed: choose **More info**, then **Run anyway**.
   (`Stratos.bat` starts it too, with a console that shows what it is doing.)

> **Note:** only the USA release is supported. If no image is found, Stratos lists every place it looked.

## Features

#### Plug and Play

Point Stratos at your disc image and play. There is no emulator to set up and no BIOS: Stratos is a native program
that reads the game's program data, models, textures, courses, sounds and music from your disc while it runs, and never
copies or unpacks it.

#### Settings Menu

Press **F1** on the keyboard or **Back** on the controller, anywhere in the game, to open the settings, drawn in the
game's own style with its fonts. The game pauses while it is open. Each row says what it does and whether it applies
now or after a restart; your changes are saved to `stratos.ini`, comments kept. Editing `stratos.ini` by hand still
works.

#### The Original Game, Exactly

Stratos's game code is a function-by-function port of the game's own program. Championship, Practice, Time Attack and
the 2-player Battle are all there, with the menus, the attract mode, records and saves, and every screen was checked
against the original. The original picture is kept too: the Saturn renderer at the game's own resolution, bit for bit.

#### HD Version

- Any internal resolution up to 8x the Saturn's, or the window's own size: 4K and beyond.
- Widescreen (16:9, 16:10, 21:9) with a Hor+ field of view. The HUD keeps its 4:3 proportions, anchored left, centre
  and right (`hud = race | fixed | stretch`).
- A modern 3D renderer: perspective-correct textures, a real depth buffer, and every model drawn in floating point from
  the game's own model data, in place of the Saturn's integer screen maths.
- An extended draw distance: the course reaches well past the game's own, its far edge fading in, with no pop-in near
  the car (`draw_distance = extended`, the default; `full` draws the whole course). Spectators and trackside objects
  across the whole wide picture, and the cars at their best level of detail at every distance.
- Nearest, bilinear or anisotropic texture filtering.

#### CRT Version

The game at its own resolution (1x, or 2x for less shimmer) shown through Stratos's own CRT shader: scanlines, an
aperture-grille, slot or shadow mask and an adjustable strength. Every picture is presented at a steady moment of the
refresh. On a 120 Hz or 240 Hz display, an experimental beam simulation draws the picture like a CRT's beam, for
sharper motion.

#### 60 Hz Game Logic

The Saturn game steps its world 30 times a second. With `GAME LOGIC = 60` (the default) the game's own step runs every
field, with its constants converted: real 60 Hz motion, not interpolation. Races, the attract mode and every screen run
at it; lap times stay close to the original's. Version 1.0.3 brings wall contacts, suspension, impacts, CPU cars and
automatic gear changes at 60 closer to the original's handling. `GAME LOGIC = 30` is the original rate.

#### Sound

The game's sound driver is reimplemented natively: its commands and its sound data played by Stratos's own mixer, with
the console's effects approximated natively. The music plays from your disc's CD audio tracks.

#### Portable and Private

Settings (`stratos.ini`) and saves (`stratos.sav`, the console's backup memory and cartridge) live beside
`stratos.exe`, so the folder can be moved or copied. Crash reports stay on your machine.

#### Updates

From 1.0.2, when you start the game, Stratos asks GitHub for its latest release, once, and nothing else. If a newer
one exists, it asks whether to update. **Yes** downloads the release, checks it against the SHA-256 GitHub publishes,
replaces the program and starts it again; `stratos.ini`, `stratos.sav` and `Stratos.bat` are never touched. **Not now**
leaves everything as it is, and that version is not offered again. To turn the check off, set `check_updates = false`
under `[game]` in `stratos.ini`.

## Known Issues

- In a widescreen picture, the attract mode's ranking table (the best times shown between demo races) is not drawn.
  The 4:3 picture shows it.
- The CRT beam simulation is experimental and needs a 120 Hz or faster display.
- Small timing differences from the console's CPU are not modelled: a few transitions can come one field early or late.
- The program is not code-signed, so Windows SmartScreen warns on the first start. Each release lists the SHA-256 of its
  files.

## FAQ

#### Is this an emulator?

No. Stratos emulates no Saturn CPU, video or sound chip. The game's logic is ported to new C++, its pictures are drawn
with Direct3D 12 and its sound by a native mixer; every model, texture, course and sound is read from your disc at run
time. The download contains no game data, no BIOS and no game binary.

#### Which version of the game do I need?

The USA release of Sega Rally Championship, as a `.chd` disc image. Other regions are not supported.

#### Does it need the Saturn BIOS?

No.

#### The game does not start or reports a problem. What should I do?

Started from `stratos.exe`, it says what went wrong in a message box; started from `Stratos.bat`, its console stays
open with the details. Update your graphics driver. If it still
fails, open an issue with that message and, if there is one, the crash report from `local\logs`.

## Building

You don't need to build Stratos to play it: download a [release](https://github.com/danisandoval/Stratos/releases/latest).
To build it yourself, see [BUILDING.md](BUILDING.md). `SOURCE_COMMIT.txt` names the exact commit this source comes
from.

## Libraries Used and Special Thanks

- [SDL3](https://github.com/libsdl-org/SDL) for the window, input and sound.
- [libchdr](https://github.com/rtissera/libchdr) with its decoders ([dr_flac](https://github.com/mackron/dr_libs) and
  others) to read the disc image.
- [DirectX Shader Compiler](https://github.com/microsoft/DirectXShaderCompiler) to build the shaders.
- [Kamata](https://github.com/danisandoval/Kamata), the author's Ridge Racer V port, for its Direct3D 12 layer.
- [Ghidra](https://github.com/NationalSecurityAgency/ghidra) to read the game's program, and
  [BizHawk](https://github.com/TASEmulators/BizHawk) with Mednafen's Saturn core as the reference Stratos was checked
  against; neither is part of Stratos.
- Third-party components and their licences: [third_party/PROVENANCE.md](third_party/PROVENANCE.md).

Stratos is free software under the GNU General Public License version 3, with an additional permission under its
section 7 for loading NVIDIA's Streamline and DLSS libraries at run time (see [LICENSE](LICENSE)). Stratos is not
affiliated with or endorsed by Sega. Sega Rally Championship is a trademark of SEGA Corporation.
