# Changelog

What changed for players in each release, newest first, in the style of
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/). A release tag's
section is its GitHub release notes: before tagging vYYYY.MM.N, add
`## [YYYY.MM.N] - YYYY-MM-DD` with the changes (Added, Changed, Fixed,
Removed). .github/workflows/release-wizard.yml stops when the tag has none.

## [Unreleased]

## [2026.12.5] - 2026-12-27

**A toolkit and CLI update: sharper pictures above your screen's
resolution.**

- **Sharper above your screen's resolution:** a render scale larger than
  the screen (4x and up on a 1440p monitor) used to sample the frame once
  a pixel, so every scale past the screen's size showed the same jaggies,
  only slower. The frame is now averaged down on Windows, macOS and Linux,
  so the extra scale smooths the edges.

### For developers

- **Pins:** xboxrecomp-cli v0.31.0 and toolkit blinx2-v0.18.2, up from
  v0.30.0 and blinx2-v0.18.1 (2026.12.4). gen/ regenerates on the next
  build (the CLI's generation key now covers middleware ranges; this game
  declares none).
- **Toolkit blinx2-v0.18.2:** netplay LAN discovery and the session mod
  hold-off; time-stretched session audio (WSOLA, bit-exact at tempo 1);
  occlusion counts at guest resolution above 1x (`occ_grid`); the
  occlusion settle budget follows `render.scale` (8 ms a 1x step, at most
  32 ms); the present averages a shrunk frame (D3D11, Metal); `det.pipe`
  and deterministic scheduling (direct wakes, one APU grant a step, the
  deterministic threads on one CPU on Linux and Windows); Android asks
  for a 60 Hz display mode and caps `render.scale` by memory.
- **CLI v0.31.0:** `[[pipeline.middleware]]`, third-party ranges whose
  functions read as the library's in gen; the new-game
  `config.default.toml` carries `det.pipe`.

## [2026.12.4] - 2026-12-25

**A toolkit and CLI update: a D3D11 renderer fix for one-frame glitches, and
cleaner analysis.**

- **No more one-frame slabs on Windows and the Steam Deck:** the D3D11
  renderer could hand a big batch of models a half-written vertex buffer
  when its ring wrapped mid-batch, so a skinned model could flash as a
  screen-wide slab for a frame (seen on BLiNX 1's ice stages). A batch
  now always gets one unbroken piece of the ring.

### For developers

- **Pins:** xboxrecomp-cli v0.30.0 and toolkit blinx2-v0.18.1, up from
  v0.29.0 and blinx2-v0.18.0 (2026.12.3). gen/ regenerates on the next
  build: the analysis no longer lifts switch-table runs as code (none in
  this game).
- **Toolkit blinx2-v0.18.1:** the D3D11 vertex ring never wraps inside a
  batch (one map per batch for all its streams and indices, grown for a
  batch larger than the ring; Metal waits for its last command buffer
  before resetting its rings; `RECOMP_PB_RING_STRESS=N` forces wraps);
  switch-table runs and `not_function` seeds stay out of the function
  list; `div`/`idiv` are defined for a zero divisor and `INT_MIN / -1`;
  `tools/translation_coverage` and `tools/ghidra_naming`; mod API v18.
- **CLI v0.30.0:** `derive` (tiered names from the names a game already
  has, and from a peer game of the same engine), `xdklib` and `xbsdb`
  (XDK library names), `gen_diff` (a regeneration changed names only)
  and `cross_match`; `[pipeline] names` may be the symbol map itself.

## [2026.12.3] - 2026-12-24

**A toolkit and CLI update: upstream xboxrecomp v0.19.0, saves from ordinary
zips, and Windows and macOS wizard fixes.**

- **Your console saves import from an ordinary zip:** the menu's saves
  import refused zips made with Windows' or macOS' own "Compress", since
  those compress their files. It now reads them, with the same size and
  integrity checks as before.
- **Windows builds get past certificate errors:** when setup's download
  failed Python's certificate check (an expired cross-signed certificate,
  or antivirus HTTPS scanning) the build stopped at NSIS or llvm-mingw.
  It now retries through Windows' own downloader, and every file is still
  checked against its pinned sha256.
- **The macOS wizard finds Homebrew when opened from Finder:** it read
  sdl3, openssl and libepoxy as missing even when they were installed, so
  macOS stayed greyed out. It now finds Homebrew, and runs one install at
  a time.

### For developers

- **Pins:** xboxrecomp-cli v0.29.0 and toolkit blinx2-v0.18.0, up from
  v0.28.0 and blinx2-v0.17.5 (2026.12.2). gen/ regenerates on the next
  build: upstream's narrow `div`/`idiv` replace this fork's lift (same
  code, other text), and every build now compiles with
  `-ffp-contract=off`.
- **Toolkit blinx2-v0.18.0:** upstream xboxrecomp v0.19.0 merged (where
  both sides fixed the same thing, upstream's fix is taken; this fork
  keeps its own pushbuffer executor); cross-host determinism for online
  co-op (vendored musl x87 transcendentals, exact `rcpss`/`rsqrtss`, x86
  default NaNs on arm64, occlusion results always waited for in the
  deterministic mode, `tools/det/compare.py`); wheel force feedback with
  a Wheel page and mod API v17; the touch layout editor
  (`touch.active_layout`); deflated entries in the saves import;
  `ARRAY_ELEMENT16` index runs in the walker (about 14% less walker time
  in heavy scenes); and the `rol`/`ror` by `cl` carry fix.
- **CLI v0.29.0:** `det replay` and `det compare`, the cross-host
  determinism gate for online co-op; `report` reads deflated save zips;
  Windows downloads retry a failed certificate check through
  `curl.exe` (Schannel); the macOS wizard finds Homebrew from a Finder
  launch.
- I took upstream's fixes wherever both sides had fixed the same bug, and
  left upstream's software rasteriser and fixed-function work out: they
  are written for upstream's own pushbuffer executor, which this fork
  does not use.

## [2026.12.2] - 2026-12-09

**A toolkit and CLI update: wheels and joysticks, render scale past 4x,
fewer draw calls, recompiler fixes that bring the game closer to the
console, and a wizard that builds on exFAT and FAT32 drives.**

- **Wheels and joysticks:** a wheel, pedal set or flight stick that is
  not a gamepad can now drive the game. On the menu's "Wheels and
  joysticks" page, turn the wheel or press a pedal to bind it, then set
  its range, dead zone and direction. On macOS and Linux (the Steam Deck
  included) for now; Windows comes later. A device you never bind is
  left alone.
- **Render scale past 4x:** the menu's Render scale is no longer capped
  at 4x; the factor is yours to pick. Only your GPU's limits lower it
  (its largest texture size), and each step costs more video memory and
  speed.
- **The wizard builds on exFAT and FAT32 drives:** a build folder on
  such a drive (a USB stick or an SD card, say) made the wizard stop and
  say the release had moved. It now builds there.
- **Fewer draw calls in busy scenes:** batches of triangles stay merged
  when the game sets the same state again, on every renderer.
- **Closer to the console:** when the game tests for zero right after
  two code paths meet, the recompiler now reads the result instead of a
  register the game has just overwritten, so the choices made that way
  come out as on the Xbox. It also locks `xchg` on memory as the console
  does, leaves the flags alone after a shift by zero, and fills memory
  in checked blocks. The game regenerates with these fixes when it
  builds.
- **A missing GPU backend** (D3D11 on a Mac without DXVK-native, for
  instance) now falls back to the CPU renderer with one log line instead
  of failing to start.

### For developers

- **Pins:** xboxrecomp-cli v0.28.0 and toolkit blinx2-v0.17.5, up from
  v0.25.0 and blinx2-v0.17.2 (2026.12.1). The lifter changes the
  generated code, so gen/ regenerates on the next build.
- **Toolkit blinx2-v0.17.3 to v0.17.5:** mod API v13 to v16 (host images
  and file-read filters, origins and `xboxrecomp_mods()` for drop-in mod
  packages, the tilt steering hooks, hidden mods); run-time text redrawn
  at the render scale (`textures.glyphs`, opt-in); an OpenGL ES 3
  backend and the Android APK with its launch page, touch layer and tilt
  steering (this game has no Android target); texture packs matched by
  level 0 after an exact miss; wheels and joysticks on the SDL hosts
  (`input.joysticks`); the overlay inside the window's safe area; and
  the lifter fixes: the zero-flag join, atomic `xchg` on memory, shifts
  by `cl` at a zero count, single reads for memory read-modify-write and
  `div`, and bounded `rep stos` fills; and `render.scale` with no fixed
  top (only the GPU's limits lower it).
- **CLI v0.26.0 to v0.28.0:** drop-in mod packages (`mods`), `--ccache`
  and per-stage generation keys, `enhance textures` AFS and TIM2
  sources, `sharpen`, level-0 keys and the ASTC stock cache, `golden run
  --backend gles`, the Android target in the wizard for games that list
  it, the wizard's headless `--prepare` and `--play` for RecompLauncher,
  and the wizard on drives that record no owner.
- `[pipeline] adx_notice = false`: `analyze` prints only the one-line
  CRI ADX finding, since this game's guest threading is settled.

## [2026.12.1] - 2026-12-03

**A toolkit and CLI update: a reworked in-game menu, the Mac wizard's
new download name and steadier code discovery when the game builds.**

- **A reworked in-game menu:** sections sit on an icon rail with a help
  pane beside them, and the pad drives it all (LT and RT page between
  sections, the right stick scrolls the help, Start closes). Resetting
  settings on the Files page asks first, and the stock theme is clearer,
  with the Atkinson Hyperlegible face.
- **Windows builds get past a broken download mirror:** the wizard's
  setup fetched NSIS from whichever SourceForge mirror it was sent to,
  and one with an expired certificate stopped Windows builds in France.
  It now tries four named mirrors, each checked against the same
  sha256.
- **The Mac wizard has a new file name:**
  `skates-wizard-<version>-macos-arm64.zip` (it was `-macos.zip`), the
  name game launchers look for. A wizard you already have still finds
  new releases.
- **Every setting in the default config:** `config.toml` now lists the
  toolkit's newer settings with a comment each (the master volume,
  ambient occlusion, overscan, the menu's size and more), and the README
  names the menu's Audio page.
- **Steadier code discovery when the game builds:** the toolkit now
  finds by itself the functions the game's hand-made lists supply, and
  no longer mistakes jump tables or padding for code.

### For developers

- **Pins:** xboxrecomp-cli v0.25.0 and toolkit blinx2-v0.17.2, up from
  v0.24.0 and blinx2-v0.17.0 (2026.12.0).
- **Toolkit blinx2-v0.17.1:** shadow volumes that count into destination
  alpha skip the Hor+ 2D layer test on both backends; function discovery
  finds the starts the seed lists carried (EH unwind funclets,
  field-store dispatch, `call; int3` ends, tail jumps) and no longer
  starts functions on switch tables or padding; the recompiler removes a
  stale `recomp_stubs_unresolved.c` once nothing is left unresolved.
- **Toolkit blinx2-v0.17.2:** the menu rework (icon rail, help pane,
  pad-first focus, reset dialog, Atkinson Hyperlegible Bold, an opt-in
  game colour theme from `[overlay.theme]`), on-screen touch controls
  for iOS and Android, iPadOS and iPhone builds, `textures.edits` edit
  packs, mod API v12 (entry registers for hooks),
  `XBOX_SET_FOLLOWS_ASPECT`, the HUD table's `[[projection]]` and
  `[[split]]` rows, fixed-function lit colours under vertex programs,
  and a POSIX contiguous-RAM mapping leak fixed.
- **CLI v0.25.0:** launcher listings (`.decompbuddy.json` at every public
  export, `recomplauncher.json` from `[wizard.launcher]`), `enhance
  textures unpack` and `repack`, doctor notes for missing
  `config.default.toml` rows, a WARNING naming unresolved indirect calls
  in golden and bench runs, and goldens must pin the menu and the stats
  overlay off; `setup` falls back to four named SourceForge mirrors when
  the NSIS download fails, `hud-map` knows `[[projection]]` and
  `[[split]]`, and `enhance overlay` makes the menu's game colour
  theme from the owner's dump.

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
