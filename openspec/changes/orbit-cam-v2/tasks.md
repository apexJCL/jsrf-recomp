# Tasks

- [x] 1.1 RE: the steering update (`0xA76E0`), the pad record it reads,
      the stock held-yaw latch (`cam+0x234/0x238`), the action state
      (`CPlayer+0xE50`), the grind and wall-ride pose helpers; a Metal
      probe over the dogenzaka replays
- [x] 1.2 `orbit_cam_logic.c`: fade weight, held steering, framing
      (step and apply); ctest cases
- [x] 1.3 The mod: three new hook slots, steering pre/post on `0xA76E0`,
      one pose pre/post for the three helpers, the framing tick in the
      solver's pre; regenerate with `skates analyze` and `skates recomp`
- [x] 1.4 Settings in the descriptor, `[mods]` keys in the default
      config, `docs/env.md`
- [x] 1.5 Gates: Mac build, ctest, `uv run pytest scripts`, ruff
- [x] 1.6 Metal goldens with the mod off; Metal mod-on smoke runs with
      every framing part on (dogenzaka, dogenzaka-corn)
- [x] 1.8 Review fixes (`notes/jsrf-orbit-cam/review-ITEM.md`): the
      hold drops outside the chase camera and on a new player state; the
      steering swap only at the outermost update; the slope tilt along the
      view; the slope spike filter; the yaw and reading helpers in the
      logic, with ctest cases. Gates rerun (Mac build, ctest, pytest, ruff,
      Metal goldens mod off, Metal smokes framing on)
- [ ] 1.7 PC D3D11 goldens (`BENCH_HOST_OS=windows`): see the tracker item for
      the result (JSRF's PC golden waits)
- [ ] 2.1 Hands-on by the user: held steering and its catch-up, the fade,
      and each framing part (vert and wall ride were not in any replay)
- [ ] 2.2 Runtime check that the vert air is action state 6 and the
      wall-ride look's direction, and whether a positive `wall_look`
      moves the view at all (the turn stops at the travel, and the mode 4
      camera may already look along it; review finding 4)
