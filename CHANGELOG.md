# Changelog

What changed for players in each release, newest first, in the style of
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/). A release tag's
section is its GitHub release notes: before tagging vYYYY.MM.N, add
`## [YYYY.MM.N] - YYYY-MM-DD` with the changes (Added, Changed, Fixed,
Removed). .github/workflows/release-wizard.yml stops when the tag has none.

## [Unreleased]

## [2026.12.0] - 2026-12-01

**Dogenzaka Hill loads again.**

### Fixed

- **No more stall on "Now Loading" before Dogenzaka Hill.** The toolkit's
  upstream merge aligned the game's memory requests to 64 KB, which
  fragmented its heap until the stage no longer fit. The game now asks
  for page alignment (`RECOMP_NT_VA_ALIGN=4096`); a value you set wins.

Known issue: the reference test still flags a visual difference on
Dogenzaka Hill now and then.

### For developers

- **Pins:** xboxrecomp-cli v0.24.0 and toolkit blinx2-v0.17.0, up from
  v0.23.0 and blinx2-v0.16.0 (2026.11.3).
- **Toolkit blinx2-v0.17.0:** upstream xboxrecomp v0.18.0 merged (its
  x86-64 MMIO forms, the `+inf` w rule, heap split and 64 KB VA
  alignment by default); mod API v11 (`input_watch`, `placement_delta`,
  `file_watch`); `RECOMP_NT_VA_ALIGN`; Hor+ post passes over the whole
  wide frame; `RECOMP_TRACE=skip`; `prof_buckets.py --top`.
- The game's own present shaders call is gone: the toolkit stages
  librashader and the presets itself.

## [2026.11.3] - 2026-11-27

**Jet Set Radio Future, from the title screen into the garage and out
onto Dogenzaka Hill, on Windows, macOS and natively on Linux.** The first
tagged release. It is an early port: a full play-through has not been
tried.

### Changed
- **The cache partition lives in memory** (`storage.ram_cache = true`, the
  toolkit's new default for every game): what the game writes to its
  scratch cache drive while it plays stays in RAM, up to the console's
  750 MB, instead of being rewritten on your disk. The game sees the same
  files. `ram_cache = false` under `[storage]` in `config/config.toml`
  puts them back on the disk.
- **The real audio DSP, on by default.** The game's own sound programs now
  run on the emulated Xbox audio DSP (reverb, effect sends, the game's own
  mix) instead of a plain stereo fold. `RECOMP_APU_DSP=0` in
  `config/launch.env` brings the old sound back.
- Fullscreen on macOS is a borderless window over the display, not a
  separate Space.
- **Breaking: new names for controls and keys** in `[input.bindings]` and
  `[input.actions]` of `config/config.toml`. The toolkit now uses upstream
  xboxrecomp's names and no longer reads the old ones, so rewrite any line
  of yours that uses them: `ltrigger` `rtrigger` `lthumb` `rthumb` become
  `left_trigger` `right_trigger` `left_thumb` `right_thumb`; `lstick_*`
  and `rstick_*` become `left_stick_*` and `right_stick_*`; `KP0`..`KP9`
  become `Numpad0`..`Numpad9`; `KPEnter` `KPPlus` `KPMinus` `KPMultiply`
  `KPDivide` `KPPeriod` become `NumpadEnter` `NumpadAdd` `NumpadSubtract`
  `NumpadMultiply` `NumpadDivide` `NumpadDecimal`; `LBracket` `RBracket`
  become `LeftBracket` `RightBracket`; `MouseLeft` `MouseRight`
  `MouseMiddle` become `Mouse1` `Mouse2` `Mouse3`. An old name logs an
  `unknown control`, `unknown input` or `unknown name` line: an old control
  name is ignored and that control keeps its default; an old key name is
  skipped but the rest of the line still applies, so a line left with no
  valid entries unbinds that control (`start = "KPEnter"` leaves Start with
  no key); an action line keeps only its valid entries.
  The game's defaults bind nothing by name, so a file without such lines
  needs no change.

### Added
- **Native Linux.** A native Linux build of the Direct3D 11 renderer
  (dxvk-native), so SteamOS no longer needs Proton. `install.sh` copies
  an existing Proton install's saves and settings over.
- **The build wizard.** Download `skates-wizard-*` for your system, point
  it at your disc image, and it builds and installs the game.
- The game runs on Windows (Direct3D 11), macOS (Metal), and natively
  on Linux and the Steam Deck: it boots to the title screen, and with a controller it
  goes into the garage and out onto Dogenzaka Hill. It is an early port: a
  full play-through has not been tried.
- **An in-game menu**: F10, Guide+A or Back+L3 held for a moment (and an
  Elite's P1 on macOS) opens it over the game to change the options while
  you play, rebind the host actions and turn mods on or off. Save keeps
  only what you changed. The game keeps running behind it and gets no
  input. On a Steam Deck, SteamOS keeps Guide+A for itself: use Back+L3,
  or bind R4 to F10 once in Steam Input (Back Grip Buttons > R4 >
  Keyboard > F10).
- **A stats strip**: F3 shows fps, frame time, pacing, scale and backend in
  the window's corner; off until you press it.
- Options in `config.toml`: render scale (up to 4x), anisotropic filtering,
  the present filter and fullscreen. The game draws as stock until you set
  one.
- **Orbit camera** (a mod, off by default): the right stick swings the
  camera around the player, 360 degrees while skating, and it eases back
  behind the player after a delay.
- Vsync (`present.vsync`) and a master volume (`audio.volume`, Audio
  page) on the menu; holding Back+L3 opens the menu as in every game.

### Fixed
- The ADX sound helper no longer spins a CPU core while it waits: on
  native Linux its CPU pressure drops from 48% to about 1%.
- The menu no longer loads the shader library on the pad thread, which
  dropped the pad on the Steam Deck.
- A pad button held while the game boots no longer fires on the first
  frame.

### For developers

- **Pins:** xboxrecomp-cli v0.23.0 and toolkit blinx2-v0.16.0, up from
  v0.17.0 and blinx2-v0.10.0.
- The `[xbe] region`, `version` and `title` keys, which older CLIs
  refused, name the reference release.
- The run-ahead walker the toolkit now turns on stays off for this game.
- **Toolkit blinx2-v0.16.0:** the dxvk-native D3D11 backend for Linux
  and librashader's D3D11 runtime there; the occlusion settle on the GPU;
  the checkpoint and semaphore defers, on by default; walker decode trims;
  `d3d11_prof` GPU timestamps and `host_prof`; PNG frame dumps on writer
  threads; `recomp --trace-stores`; `RECOMP_TRACE=suspend`; flags assigned
  at joins the recompiler cannot follow; the NOTICE's LGPL list and the
  patched librashader.so.
- **CLI v0.23.0:** `package` for native Linux, with the migration from a
  Proton install; `.recomp.json` for recomp.fyi; `doctor` warns on menu
  drift; `disc run` and `disc list`; `bench golden` ships hdd seeds and
  pad files to native Windows hosts; the build wizard's redesign (welcome,
  update path, help report); `enhance` packs v4 to v6 (recolour, mips,
  detile, dering, tone flattening); `report` replays menu bug reports; a
  disk-floor guard.
