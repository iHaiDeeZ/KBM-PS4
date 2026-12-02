<p align="center">
  <img src="docs/images/banner.png" alt="KBM-PS4: a USB keyboard and mouse as a DualShock 4" width="100%">
</p>

<p align="center">
  <a href="https://github.com/iHaiDeeZ/KBM-PS4/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/iHaiDeeZ/KBM-PS4?label=release&color=5cc8f5"></a>
  <img alt="PS4 homebrew" src="https://img.shields.io/badge/PS4-homebrew-1f5fd6">
  <img alt="GoldHEN payload" src="https://img.shields.io/badge/GoldHEN-payload%20%2B%20app-39c9a6">
  <a href="LICENSE"><img alt="MIT" src="https://img.shields.io/badge/license-MIT-f2b84b"></a>
</p>

<h3 align="center">Your USB keyboard and mouse, as the PS4's controller. Everywhere.</h3>

<p align="center">
  <a href="https://github.com/iHaiDeeZ/KBM-PS4/releases/latest"><b>⬇ Get the latest release</b></a> ·
  <a href="#getting-started">Getting started</a> ·
  <a href="#the-mouse-what-it-can-and-cant-do">The mouse's limits</a> ·
  <a href="#controls">Controls</a> ·
  <a href="#the-app">The app</a> ·
  <a href="#faq">FAQ</a> ·
  <a href="#thanks">Thanks</a>
</p>

---

> [!IMPORTANT]
> **The mouse is not a PC mouse in most games.** It becomes the right stick, and a stick only tells a
> game how *fast* to turn its camera. Every game caps that speed (usually 200 to 450 degrees a second),
> so small corrections and tracking come out close to 1:1, but fast flicks are cut short or arrive late.
> No keyboard-and-mouse converter can get past a game's own cap. Games that read a USB mouse
> themselves, like Terraria, get the real mouse instead. Details in
> [The mouse: what it can and can't do](#the-mouse-what-it-can-and-cant-do).

## Overview

KBM-PS4 turns a USB keyboard and mouse plugged into a jailbroken PS4 into a DualShock 4 that the whole
console believes in: the home screen, the PS button, the quick menu and every game. Keys press the
controller's buttons, WASD is the left stick and the mouse is the right stick.

It comes in two parts:

- **The converter** (`kbm.bin`), a GoldHEN payload. It takes the keyboard and mouse from the system,
  adds a virtual DualShock 4 for your user, and turns your real controller off so games read the new one.
- **The app** (KBM-PS4), a homebrew app that starts and stops the converter, edits your bindings and
  mouse settings, and shows what each key does.

<p align="center">
  <img src="docs/images/home.png" alt="The app's Home screen" width="49%">
  <img src="docs/images/bindings.png" alt="The Bindings screen" width="49%">
</p>

## Highlights

**A real controller to the system**
- The PS button, the quick menu, the home screen and games all respond, because the PS4 sees an
  actual DualShock 4 assigned to your user.
- Your own DualShock 4 is turned off at start (games only read a user's one controller), and comes back
  with its PS button once you stop.
- Keyboards and mice plugged in later are found within a few seconds; a dongle that drops out comes back.

**Every key can be anything**
- Every controller button, the D-pad, the left stick, the touch pad and the PS button take up to four
  keys or mouse buttons each.
- All keys of a USB keyboard are available, F13 to F24 and the extra ISO key included, plus up to eight
  mouse buttons and the wheel.
- Rebind from the app by pressing the key you want; without the converter running, pick it on an
  on-screen keyboard.

**Made for PS2 Classics too**
- Start and Select come from a click on the touch pad's right and left thirds, the way PS2 Classics
  read them (Tab and Backspace by default).

**A mouse that aims as well as a stick allows**
- Sensitivity is set like on a PC, in cm of mouse per full turn.
- A one-minute **turn test** in each game measures its dead zone (size and shape) and turn speeds, so
  the same mouse movement turns the view by the same angle, up to the game's top speed.
- Games that read a USB mouse themselves get it handed over while they run (Terraria for now).

**An app to see what happens**
- The **Tester** lights every key you press on a keyboard picture, and what it drives on a controller.
- The **Mouse check** draws your mouse's path, the stick the converter sends, and the view's path.

## The mouse: what it can and can't do

A mouse and a stick aren't the same kind of control. A mouse says *where* to look: move it and the view
moves that far. A stick says *how fast* to turn: push it and the view keeps turning at a speed the game
chooses, up to the game's top speed. The converter turns mouse movement into stick pushes, and the game
does the rest.

Measured with the converter's own code on a simulated game with a 240 °/s top speed:

| You move the mouse | On a PC | Through the stick |
|---|---|---|
| A small 3° correction | 3° in 100 ms | 3° in 113 ms |
| Tracking at 60 °/s | 1:1 | 1:1 |
| A 90° flick in 120 ms | 90° in 120 ms | **30°** (or all 90° by 375 ms with catch-up on) |
| A 180° turn in 250 ms | 180° in 250 ms | **60°** |

So:

- **Fine aim and tracking feel right**, once the game's turn test is done.
- **Fast flicks can't match a PC.** The game won't turn faster than its top speed for any controller.
  Raise the game's own camera sensitivity to the maximum and turn off its "look acceleration" if it has
  one: that raises the cap, the only lever there is.
- **Games with turn acceleration** (the view starts slow and speeds up while the stick is held) feel
  slower still, and the converter can't undo that.
- **Getting past the cap means changing the game**, one game at a time. That isn't part of this release.

What works best, in order:

| Games | What you get |
|---|---|
| Games that read a USB mouse themselves (Terraria) | The real mouse, exactly like on a PC |
| Every other game, after its turn test | Close to 1:1 for slow and medium moves; fast moves capped by the game |
| Every other game, without a turn test | The converter guesses the game's speeds; slow moves can be off |

## Getting started

**You need:** a jailbroken PS4 with **GoldHEN** and its **BIN loader** turned on (developed on firmware
13.52), a USB keyboard and a USB mouse (wired, or a wireless one with its USB receiver).

1. Grab **`KBM-PS4-vXX.XX.pkg`** from the [releases page](https://github.com/iHaiDeeZ/KBM-PS4/releases/latest)
   and install it with GoldHEN's **Package Installer**.
2. Plug the keyboard and mouse into the PS4.
3. Open **KBM-PS4** and press **Start converter**. A notification says what it took, your DualShock 4
   turns off, and from now on the keyboard and mouse are your controller.
4. In each game you play with the mouse, set the game's own camera sensitivity high, then press
   **Alt+T** and follow the turn test's six steps (Space marks, Esc stops).

> **Note:** the app sends the converter to GoldHEN's BIN loader on port 9090. If it says the BIN loader
> isn't answering, turn it off and on in GoldHEN's settings. You can also send `kbm-vXX.XX.bin` from a PC
> with any BIN sender.

**Stopping:** press **Stop converter** in the app, or **Ctrl+Alt+End**. The keyboard and mouse go back to
the PS4; press the PS button on your DualShock 4 to turn it on again.

## Controls

### Default bindings

| Keyboard and mouse | DualShock 4 |
|---|---|
| W A S D | Left stick |
| Mouse | Right stick |
| Space | Cross |
| Ctrl | Circle |
| E | Triangle |
| R | Square |
| Q / F | L1 / R1 |
| Right click / Left click | L2 / R2 |
| Shift / Middle click | L3 / R3 |
| Arrow keys, wheel up / down | D-pad |
| Enter | OPTIONS |
| Home | PS button |
| Tab / Backspace | Touch pad right / left third (Start / Select in PS2 Classics) |

Change them in the app's **Bindings** screen or in `/data/kbm/config.ini`.

### Hotkeys while the converter runs

| Press | To |
|---|---|
| Ctrl+Alt+End | Stop the converter |
| Alt+PgUp / Alt+PgDn | Mouse faster / slower (1 cm per turn) |
| Alt+T | Start the turn test (Space marks, Esc stops) |
| Alt+M | Give the mouse to the game, or take it back |
| Alt+Delete | Turn real controllers off |

## The app

<p align="center">
  <img src="docs/images/mouse.png" alt="The Mouse screen with the mouse check" width="49%">
  <img src="docs/images/tester.png" alt="The Tester" width="49%">
</p>

| Screen | What it does |
|---|---|
| Home | Start, stop or restart the converter; the keyboard, mouse and DualShock 4 it took or turned off; mouse speed |
| Bindings | Every button on a controller picture. Cross rebinds (press the key you want), Square adds one, Triangle clears, OPTIONS restores the default |
| Mouse | Sensitivity, your mouse's DPI, up/down speed, smoothing, catch-up, dead zone (size and per axis), the game's frame rate, wheel step, mouse to every game; the mouse check; the game's measured curve and **Run turn test** |
| Tester | Press anything: the key lights on a keyboard picture, the mouse button on a mouse, and what it drives on a controller. Hold Circle to leave |
| Devices | The USB devices taken, the controllers, a switch for looking for new keyboards and mice, and the converter's log |

Moving around: **L1 / R1** switch screens, **Cross** selects, **Circle** goes back.

## Your files

Everything sits in **`/data/kbm/`**:

- `config.ini`: your bindings and mouse settings, with notes. Edit it over FTP if you like: the converter
  applies changes within a second.
- `kbm.log`: what the converter did (the app's Devices screen shows it).
- `status`: what the converter is doing right now, for the app.

## FAQ

**Why doesn't the mouse turn the camera as fast as on a PC?**
The game caps how fast a stick can turn its camera, and the mouse goes through the stick. See
[The mouse: what it can and can't do](#the-mouse-what-it-can-and-cant-do).

**The view only moves straight or diagonally, never in between.**
The game ignores small pushes on each axis on its own. Run the turn test (Alt+T): its second step
finds that out and the converter makes up for it.

**Why is my DualShock 4 off?**
Games only read one controller per user. While the converter runs, that has to be the virtual one. Stop
the converter and press your DualShock 4's PS button.

**I turned my DualShock 4 on while the converter ran and the PS4 asked who's using it.**
The virtual controller holds your user, so the DualShock 4 needs another one. Stop the converter first.

**Does it work online?**
The PS4 sees a normal controller. Some games' rules don't allow keyboard-and-mouse adapters in online
play, so check the game's rules before playing online with it.

**My keyboard's media keys do nothing.**
They come through a separate USB channel the converter doesn't read yet.

## Good to know

- The converter turns real controllers off when it starts (switch that off in Devices) and stops by
  itself after two minutes without a keyboard or mouse.
- A new version of the converter needs the running one stopped first (the app's Restart does both).
- Wireless keyboards that pair over Bluetooth aren't read; use one with a USB receiver.
- `tools/stick-lab.html` is the mouse-to-stick code running in a browser: move your mouse and watch the
  emulated stick and a simulated game camera. Useful for trying settings away from the console.

## Building

- The converter: `kbm/` with the [ps4-payload-sdk](https://github.com/Scene-Collective/ps4-payload-sdk)
  (`PS4SDK=~/ps4-payload-sdk make`).
- The app: `app/` with [ps4-kit](https://github.com/iHaiDeeZ/ps4-kit) (`app/build.sh` in WSL). Its art
  comes from `app/tools/make_assets.py`, and `app/pc/build.sh` renders every screen on a PC.
- `common/kbm_settings.h` is shared by both: the settings file and the mouse-to-stick mapping.

## Thanks

- **[GoldHEN](https://github.com/GoldHEN)**: the BIN loader and plugin loader that make payloads easy
- **[Scene Collective's ps4-payload-sdk](https://github.com/Scene-Collective/ps4-payload-sdk)**: the
  converter is built with it
- **[OpenOrbis](https://github.com/OpenOrbis)**: the PS4 toolchain behind ps4-kit
- **[stb](https://github.com/nothings/stb)** by Sean Barrett: fonts and images in the app
- **Roboto** (Google) and **Liberation Mono** (Red Hat): the app's fonts, under the SIL Open Font License

## License and disclaimer

The code is released under the **MIT License**, see [LICENSE](LICENSE). The fonts keep their own
licences (`app/assets/fonts/`).

This is a fan-made project with no ties to Sony Interactive Entertainment. PlayStation, PS4 and
DualShock are trademarks of Sony Interactive Entertainment; Terraria is a trademark of Re-Logic. Use it
on your own console, with games you own, and at your own risk.
