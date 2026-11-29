<p align="center">
  <img src="docs/rogue-thunder/logo.jpg" alt="Rogue Thunder" width="760">
</p>

# Rogue Thunder

**War Thunder-style mouse flight for Star Wars: Rogue Squadron II – Rogue Leader on PC.**

Rogue Thunder is a fork of [Red Two](https://github.com/gminustwo/red_two) (v1.4), the static
recompilation of the GameCube game for PC. It adds a mouse-and-keyboard way to fly: you point
with the mouse, and the craft flies there.

<p align="center">
  <a href="../../releases/download/v1.4.1/rogue-thunder-demo.mp4">
    <img src="docs/rogue-thunder/preview.webp" alt="Rogue Thunder gameplay preview" width="760">
  </a>
  <br>
  <a href="../../releases/download/v1.4.1/rogue-thunder-demo.mp4"><b>Full gameplay demo</b> (2 min 15 s, MP4)</a>
</p>

**No game data is included.** As with Red Two, you need your own disc image of the USA release
(`GSWE64`, revision 0), for the download as for your own build.

## What it adds

- **Mouse aim.** The mouse moves an aim point (the reticle's outer ring) and the craft turns and
  banks to fly to it, as in War Thunder. It works for every craft, up to straight up and down.
- **A camera that looks where you aim.** The chase camera follows the aim and the craft catches
  up. The game's own special views still happen: the cockpit, the Y-wing's bombing view, the
  snowspeeder's tow cable view and the pull-back when an enemy is on your tail.
- **Keys on top of the mouse.** Pitch, roll and yaw keys nudge the craft without moving the aim;
  let go and it flies back to the aim.
- **A throttle that stays where you leave it**, with a bar beside the shield display. Past the
  top is the boost: S-foils closed on the X-wing and B-wing, the speed burst on the A-wing,
  T-16 and snowspeeder.
- **Free look.** Hold a key to look around without changing course.
- **The Falcon's turret** (Death Star Escape) is aimed with the mouse.
- **Controllers still work.** Push the stick and it has the craft; move the mouse and the mouse
  has it again. Everything else is Red Two as it is.

## Controls in flight

| Input | What it does |
| --- | --- |
| Mouse | Moves the aim. The craft flies to it. |
| Left / right / middle button | Fire (A) / secondary (B) / targeting computer (Y) |
| `W` / `S` | Nose down / up |
| `A` / `D` | Roll left / right |
| `Q` / `E` | Yaw left / right |
| `Shift` / `Ctrl` | Throttle up / down. It stays where you leave it. |
| `Shift` held at the top | Boost, until you press `Ctrl` (or fire, on S-foil craft) |
| `Ctrl` held | Full brake at once; the craft returns to the throttle when you let go |
| `C` held | Free look |
| `F1` | Red Two's menu |

The settings are in the menu under **F1 > Controls > MOUSE FLIGHT**: mouse flight on or off, aim
speed, turn response, invert mouse Y, whether the camera follows the aim, and whether the keys
above are used. With mouse flight off the game plays exactly as Red Two.

## Get it

### Download (Windows)

1. Download `RogueThunder-v1.4.1-windows-x64.zip` from the [Releases](../../releases) page and
   unzip it anywhere. It contains the game's code in recompiled form, none of its data.
2. Start `red_two.exe` and choose your disc image (`.iso`, `.gcm`, `.rvz` or `.wia`) on the
   launcher's disc page.
3. Start a mission and move the mouse.

Coming from Red Two: copy the `user` folder of your Red Two into the Rogue Thunder folder to
keep your settings, saves and texture packs. Rogue Thunder takes its updates from this
repository's releases, not from Red Two's.

### Build it yourself

The build is Red Two's own; it recompiles the game from your disc. On Windows (Visual Studio 2022
Build Tools, CMake 3.25+, Ninja, clang-cl):

```powershell
git clone --recursive https://github.com/MajorDump/rogue-thunder
cd rogue-thunder
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Disc "<your Rogue Leader disc image>"
build\windows\red_two.exe
```

Linux, the Steam Deck and macOS build the same way as Red Two (see
[README.RedTwo.md](README.RedTwo.md)). Rogue Thunder has only been played on Windows so far.

### Add it to a Red Two checkout you already have

The mouse flight itself is one commit on top of Red Two v1.4, tagged `mouse-flight-1.4.1`
(without this fork's name, page and update source):

```powershell
git remote add rogue-thunder https://github.com/MajorDump/rogue-thunder
git fetch rogue-thunder --tags
git cherry-pick mouse-flight-1.4.1
```

or as a patch: `https://github.com/MajorDump/rogue-thunder/compare/v1.4...mouse-flight-1.4.1.patch`.
Nearly all of it is one new file, `src/runtime/mouse_flight.cpp`; the rest are small hooks.

## Notes

- Mouse flight needs the USA release, like Red Two itself: it reads the game's own state at fixed
  places.
- The enemy-on-your-tail view looks along your aim, not along the craft's nose as in the original,
  so in a hard turn the enemy can slide out of the picture.
- Optional tuning, as environment variables set before the start: `R2_MOUSEFLIGHT_THROTTLE_SECS`
  (seconds for the throttle to travel from the middle to either end, 0.67), `R2_MOUSEFLIGHT_BANK_GAIN`
  (how readily the craft banks into a turn, 1), `R2_MOUSEFLIGHT_BOMB_TILT` (degrees the bombing
  view looks below the aim, 16).

## Problems

For anything about mouse flight, open an issue [here](../../issues), not on Red Two, and attach
the session log (`user\logs` next to `red_two.exe`; its first line reads "Red Two 1.4.1 (Rogue
Thunder)"). For everything else see [README.RedTwo.md](README.RedTwo.md).

## Credits

- [Red Two](https://github.com/gminustwo/red_two) by gminustwo: the recompilation, the runtime
  and everything Rogue Thunder is built on.
- [MouseFlight](https://github.com/brihernandez/MouseFlight) by Brian Hernandez: the mouse aim,
  camera rig and autopilot that the mouse flight is made after.

## Legal

Rogue Thunder, like Red Two, is released under the [MIT License](LICENSE). It covers this
repository's own code only, not the game's code that a build (and the prebuilt download)
contains in recompiled form.

This repository contains no code or assets from the game. Star Wars and Rogue Leader are
trademarks of Lucasfilm Ltd.; GameCube is a trademark of Nintendo; War Thunder is a trademark of
Gaijin. This project is not affiliated with or endorsed by any of them.
