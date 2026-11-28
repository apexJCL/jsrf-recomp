# Tasks

- [x] 1.1 RE: the chase solver and pose helper keep the eye state's
      direction; the drag is the player's move between calls; the cut flag
      `CPlayer+0xE5C`
- [x] 1.2 `orbit_cam_logic.c`: `orbit_tick` (the hold), the ease-out, the
      action's own rate; ctest cases on a string-camera simulator (a full
      turn while skating, the hand-back's rate, jolt, release and drag)
- [x] 1.3 The mod: the hold in the solver's pre, dropped on a teleport, a
      new player and a cut; new defaults; version 3
- [x] 1.4 `packaging/config.default.toml`, `docs/env.md`
- [x] 1.5 Gates: Mac build, ctest
- [x] 1.6 PC Windows build (bench host-win, exe 5ccf02f43c8c) and the D3D11
      golden with the mod off: title, dogenzaka, dogenzaka-corn pass;
      garage INCOMPLETE on the first run (its flake), pass on the
      rerun
- [x] 1.7 Review fixes (`notes/jsrf-orbit-cam/review-ITEM.md`): no
      release on a pushed tick (delay 0), follow released only behind the
      travel, the held distance from the last player position (the ease is
      0.2, read from the XBE), the swing's side latched near 180 degrees,
      the curve and hold-mode notes in design.md and the menu; ctest cases
      for each, and the simulator eases as the solver does. Gates rerun
- [x] 1.8 Review round 2: the held distance is the longer of the one from
      the player now and from the last position (R2-1: the stock trail
      behind kept), the latch side dropped on ticks with no swing and kept
      per swing (R2-2); ctest cases for the distance behind at a boost and
      a stick push that takes the hold back mid hand-back. Gates rerun
- [ ] 2.1 Hands-on by the user: the 360 while skating, the hand-back's
      feel at 2 s, 1 s and 60 deg/s, the action's rate (it stops dead
      within a degree), hold mode's take-back
- [ ] 2.2 Runtime check of the full turn while skating (a probe or a replay
      with the mod on)
