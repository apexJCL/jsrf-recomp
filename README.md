# Jet Set Radio Future

<!-- xbr:badges -->
[![Release](https://img.shields.io/github/v/release/apexJCL/jsrf-recomp)](https://github.com/apexJCL/jsrf-recomp/releases/latest) ![Windows](https://img.shields.io/badge/Windows-x64-0078D6) ![macOS](https://img.shields.io/badge/macOS-Apple%20silicon-000000?logo=apple) ![Linux](https://img.shields.io/badge/Linux-testing-FCC624?logo=linux&logoColor=black) ![Steam Deck](https://img.shields.io/badge/Steam%20Deck-Proton-1A9FFF?logo=steamdeck)
<!-- /xbr:badges -->

![A grind through the crowd in the attract demo, at render scale 3, on a Mac](docs/images/hero.png)

A static recompilation of the Xbox's *Jet Set Radio Future*: the game's
own code, turned into a native program for Windows and the Mac, which also
runs on a Steam Deck or a Linux PC through Proton (a native Linux build is
in testing), all built from your own disc. It needs no disc in a drive once
it is built, draws sharper and wider than the Xbox did, and keeps the
game's own sound mix.

**An early port:** it boots to the title screen, and with a controller it
goes into the garage and out onto Dogenzaka Hill. A full play-through has
not been tried yet ([Status](#status)).

## Highlights

- **Orbit camera:** the right stick swings the chase camera around your
  skater, a full 360 degrees while you skate, and it eases back behind you
  (a mod, off until you turn it on).
- **The game's own sound mix:** its sound programs run on the emulated Xbox
  audio DSP, with the reverb and effect sends the game asked for, not a
  plain stereo fold.
- **Widescreen that shows more:** 16:9, 16:10 or 21:9 widen the view at
  the sides instead of stretching the 4:3 picture.
- **Render scale with no fixed top:** the 3D at 2560x1920 at 4x, and
  higher where your GPU allows, instead of the Xbox's 640x480, changed
  live from the menu.
- **Sharper streets:** anisotropic filtering up to 16x keeps the paving
  and walls crisp where they run away from the camera.
- **CRT and upscaling shaders:** crt-lottes and crt-hyllian for an old
  TV's scanlines, fsr to upscale, and profiles of your own.
- **An in-game menu:** F10, Guide+A or Back+L3 opens it over the running
  game; the pad drives every page, and Save keeps only what you changed.
- **Plays with a controller:** use a pad on every platform, rebind the
  host actions in the menu, and use Back+L3 on a Steam Deck.
- **A stats strip:** F3 shows fps, frame time, pacing, scale and backend in
  a corner of the window.
- **Your saves, kept per game:** an installed game keeps its saves in its
  own folder, next to its settings and logs.

Every enhancement is off, or at the Xbox's setting, until you change it:
out of the box the game draws as it did on the console
([Mods and enhancements](#mods-and-enhancements)).

![The city behind a skater at render scale 1, as on the Xbox, and at render scale 3: the skater, the signs and the building edges are sharp at 3](docs/images/pair-scale.png)

![The street in the attract demo at 4:3, as on the Xbox, and at 16:9, which shows more at the sides](docs/images/pair-aspect.png)

## Get started

You need your own copy of the game: there is no game data or game code in
this repository or its releases.

<!-- xbr:readme:download -->
> [!TIP]
> **Get the builder:** download the wizard for your computer from the
> [latest release](https://github.com/apexJCL/jsrf-recomp/releases/latest),
> point it at your own disc image, and it builds and installs the game for you.
>
> | Your computer | Download |
> |---|---|
> | Windows 10 or 11 (x86-64) | `skates-wizard-<version>-windows-x64.zip` |
> | Mac (Apple silicon) | `skates-wizard-<version>-macos-arm64.zip` |
> | Steam Deck or Linux PC | `skates-wizard-<version>-linux-x64.tar.gz` |
<!-- /xbr:readme:download -->

<!-- xbr:readme:release -->
> [!IMPORTANT]
> **Supported game version.** This port is built for one release of
> Jet Set Radio Future only:
>
> | | |
> |---|---|
> | Title | Jet Set Radio Future |
> | Title ID | `0x5345000A` |
> | Region | NTSC-U |
> | Version | 1 |
> | `default.xbe` sha256 | `fd19055756719893c466302809b433b785ecf5732df0441286f3f605f0f3ef9c` |
>
> The wizard checks your copy on its Dump page before it builds; by hand,
> `./skates fingerprint /path/to/your/disc.iso` says the same. Another
> region or version is **not supported**: it warns "another release", and
> the game may crash or misbehave. A modded copy warns too.
<!-- /xbr:readme:release -->

## How the builder works

<!-- xbr:readme:wizard -->
- Checks your computer and fetches the build tools it needs, each download
  checked against a known checksum. It sends nothing of yours.
- Checks your disc image or game folder, and says before building when it
  is another release or a modded copy.
- Builds an installer for this computer, or for another one: a Windows setup
  program, a Mac app (`.dmg`) or a Steam Deck bundle that adds the game to
  Steam.
- Lets you pick the basic options before building:
  - Render scale
  - Start fullscreen
- Makes small updates for a device that already has a build, and reuses
  most of the work when you build again.
<!-- /xbr:readme:wizard -->

By hand, one command does the same for this computer:

```sh
./skates /path/to/your/disc.iso
```

Step by step, with the SmartScreen and Gatekeeper prompts, and the by-hand
route: [docs/playing.md](docs/playing.md#build-the-game).

## Status

On Windows, the Mac and the Steam Deck the game boots past the logos to
the title screen, and with a controller it goes into the garage and out
onto Dogenzaka Hill. The native Linux build is still in testing.

| You play on | Graphics | State |
|---|---|---|
| Windows 10 or 11 | Direct3D 11 | Played by hand, at a stable frame rate. |
| Steam Deck, Linux (Proton) | Direct3D 11 (DXVK) | Tested: title screen, the garage and Dogenzaka Hill. |
| Steam Deck, Linux (native, testing) | Direct3D 11 (DXVK-native, Vulkan) | Builds with `skates package linux`; boots to the title and the attract demo. Not in the wizard yet. Shader presets in Game Mode and the keyboard: [docs/playing.md](docs/playing.md#platforms). |
| Mac (Apple silicon) | Metal | Tested: title screen, the garage and Dogenzaka Hill. |

Top known issues (all of them: [docs/playing.md](docs/playing.md#known-issues)):

- A full play-through has not been tried.

## Saves

An installed game keeps its saves in its own `hdd/` folder; where they go
without the launcher: [docs/playing.md](docs/playing.md#saves).

## Features in detail

![A skater flies past the 736 building](docs/images/demo-736.png)

![Fire on the street by the buses](docs/images/demo-buses.png)

![A grind under the overpass](docs/images/demo-overpass.png)

### The in-game menu

F10 on the keyboard (Guide+A, or Back+L3 held on a pad) opens a menu over
the game while it keeps running. Its pages: Render (scale, aspect,
filtering), Shaders, Audio (volume), Mods, Stats and Controls. Most
settings apply at once; Save keeps what you changed.

![The in-game menu's Render page over the VS mode stage select](docs/images/menu.png)

### Mods and enhancements

Every mod is off, or at the Xbox's setting, unless the table says
otherwise. Open the in-game menu, go to the page in the table and change
the option; most apply at once, and Save keeps them for the next start.

| Mod | Menu page | What it does | Default |
|---|---|---|---|
| **Render scale** | Render | Draws the 3D at a whole multiple of the Xbox's 640x480, with no fixed top: sharper, slower. | 1 |
| **Aspect ratio** | Render | Widescreen: 16:9, 16:10 or 21:9 show more at the sides instead of stretching the picture (from the next start). | 4:3 |
| **Anisotropic filtering** | Render | Sharper ground and walls seen at a slant: 2, 4, 8 or 16. | 0 |
| **Overscan crop** | Render | Crops the border an old TV hid, and zooms the rest (4:3 only). | 0 |
| **2D on guest grid** | Render | Keeps 2D art on the Xbox's pixel grid at render scale 2 and up, so tiled menus and HUD show no seams. | off |
| **Scaling filter** | Render | How the picture is stretched to the window: nearest is crisp, linear smooth, integer whole multiples only. | nearest |
| **Profile** | Shaders | A shader over the picture: crt-lottes, crt-lottes-fast or crt-hyllian for an old TV's look, fsr to upscale. | Off |
| **Orbit camera** | Mods | The right stick turns and tilts the chase camera, which fades back behind you as you skate; first person moves to a button. | off |

#### Render scale

The Xbox drew every game at 640x480. Render scale 3 draws the 3D at
1920x1440; Render > Render scale changes it while you play (pictured in
[Highlights](#highlights)).

#### Aspect ratio

Render > Aspect ratio > 16:9 keeps the game's height of view and shows
more at the sides; it takes effect at the next start (pictured in
[Highlights](#highlights)).

#### Anisotropic filtering

Render > Anisotropic filtering > 16 keeps a texture sharp where it runs
away from the camera, as a road or a floor does.

![The paved street ahead of the crowd with anisotropic filtering 0, as on the Xbox, and 16: the paving joints stay sharp up the street at 16](docs/images/pair-aniso.png)

#### Overscan crop

A still shows only a zoom. Its origin: a TV of the time hid a band around
the picture, so console games kept their HUD away from the border, and
some left junk there. Overscan crop cuts that band and fills the window
with the rest. It works at 4:3 only.

#### 2D on guest grid

Above render scale 1 the 3D gets sharper, but 2D art made of tiles (menus,
the HUD, fonts) can show thin seams where the tiles meet, because each tile
now samples between the Xbox's pixels. This keeps 2D on the Xbox's own
pixel grid, as at scale 1: no seams, blockier 2D art.

A still shows nothing here. Its origin: Jet Set Radio Future's title
screen and HUD show no seams at render scale 3, so their 2D art looks the
same with this off and on. It is there for games whose tiled 2D does seam.

#### Scaling filter

The Xbox drew for a TV; a window is larger, so the picture is stretched to
fit. Nearest keeps every pixel sharp, linear blends them for a softer
picture, and integer scales by whole multiples only, with a border, so
every pixel is the same size.

![The crowd on the street with the nearest filter, and with linear: the people's square pixels blend into soft edges with linear](docs/images/pair-filter.png)

#### Profile

Shaders > Profile > crt-lottes draws the picture like an old TV, with
scanlines and a shadow mask; crt-hyllian is another look, and fsr is
AMD's upscaler instead. The Shaders page tunes each one, and saves a chain
of them as a profile of your own.

## Build requirements and common gotchas

- About 15 GB free for the build, plus room for the installer.
- A Windows 10 or 11 PC, an Apple silicon Mac, or a Steam Deck or Linux PC
  (in Desktop Mode on the Deck).
- An internet connection for the first build (the tools download once).
- Your copy is the supported version (the box above).

The failures players hit most:

- **"Another release":** your disc is another region or revision than the
  one this port is made from. The build may stop, or the game misbehave.
- **Mac: "the app is damaged" or cannot be opened:** that is Gatekeeper.
  Right-click the app and pick Open, once.
- **Steam Deck: the first launch shows only a notice for a few minutes:**
  it is downloading Proton; the notice closes when the game starts.

The rest: [docs/playing.md](docs/playing.md#troubleshooting).

## Report a bug

[Open a bug report](https://github.com/apexJCL/jsrf-recomp/issues/new?template=bug_report.yml):
the form asks for what I need (your game version, the build version, where
you play, your settings and the logs). Never attach game files, a disc
image, a save or a built bundle. Problems with the wizard or the `./skates`
commands themselves go to
[xboxrecomp-cli's issues](https://github.com/apexJCL/xboxrecomp-cli/issues).

## More documentation

| Document | For |
|---|---|
| [docs/playing.md](docs/playing.md) | building by hand, installing, the options, the in-game menu, known issues, troubleshooting |
| [docs/developers.md](docs/developers.md) | how the port works, building from source, the toolchain and its pins, contributing |
| [CHANGELOG.md](CHANGELOG.md) | what changed for players in each release |

**Sister project.** [BLiNX 2: Masters of Time & Space](https://github.com/apexJCL/blinx2-recomp)
is recompiled with the same toolkit, and is the furthest along.

## Legal

This repository contains **no game data and no game code**: no game files,
assets or saves, and no lifted (recompiled) game code. `src/recomp/gen/` is
generated on your machine by the pipeline and is never committed.

To build it you need your own legally obtained copy of Jet Set Radio
Future. The game and its assets belong to their respective owners; this
project is not affiliated with them.
A bundle made by `skates package` contains your copy of the game and code
generated from it: it is for your own machines only, and is not yours to
redistribute.

### License and credits

MIT, see [LICENSE](LICENSE). Parts of `src/main.c`, `src/recomp_manual.c`
and `CMakeLists.txt` started from xboxrecomp's MIT-licensed new-game
templates; the license file carries that notice too. The toolkit that the
build links in statically carries LGPL-2.1 APU code extracted from xemu: if
you distribute a built binary, read [NOTICE](NOTICE) first.

Built on [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) by sp00nz,
through the [apexJCL/xboxrecomp](https://github.com/apexJCL/xboxrecomp) fork, and on
[xboxrecomp-cli](https://github.com/apexJCL/xboxrecomp-cli).
