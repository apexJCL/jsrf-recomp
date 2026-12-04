# Tasks

- [x] 1.1 Assessment and defaults on the tracker item (phase 1)
- [x] 1.2 `orbit_cam_logic.c` and ctest `orbit_cam`
- [x] 1.3 The mod: descriptor, controls, hooks on `0xA5B60` and
      `0xA3360`, wrappers for readInput and the CPlayer exec; regenerate
      with `skates analyze` and `skates recomp`
- [x] 1.4 One env key, `docs/env.md` row, `[mods]` keys in the default
      config
- [x] 1.5 Gates: Mac build, ctest, `uv run pytest scripts`, ruff
- [x] 1.6 Metal hand check with the mod on (dogenzaka-corn replay plus
      right-stick steps): turn direction, tilt sign and limits, first
      person on and off on r3, follow behind the travel; ground speed
      measured for `MOVE_REF`
- [x] 1.7 Metal goldens with the mod off
- [ ] 1.8 PC D3D11 goldens (`BENCH_HOST_OS=windows`): the PC build passes;
      the golden waits for the tracker item (bench golden cannot ship JSRF's hdd
      seed to a native Windows host)
- [x] 1.9 Review 1 fixes: the follow swing is not the mod's turn, the
      action's recentre ends (a degree, or a full turn's time), one
      first-person toggle a tick, the hidden stick per exec, the time step
      in this design, the Recentre action's missing binding explained;
      ctest cases for each
- [x] 1.10 Dormant path: a Metal run with the menu on and the mod off has
      the same frame hashes as the menu-off run. Result (2026-11-08): every
      gameplay frame the goldens check (dogenzaka, dogenzaka-corn) is EXACT
      in both runs, and `golden check --allow-enhance menu.enabled=on`
      passes the menu-on run. The title and garage hashes differ between
      the two runs at the same flip numbers: the title anchor landed 14
      flips early in the menu-off run, which ran at 16.8 fps against
      54.2 fps. That is wall-clock pacing, and the menu-on run is the
      closer of the two to the references
- [ ] 2.1 Hands-on by the user (feel of the speeds and the follow)
