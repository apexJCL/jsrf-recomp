# jsrf-orbit-cam

## Why
The tracker item, from the spike. Stock JSRF has no camera control in
third person. The chase camera is a string camera that drags behind the
skater, and the right stick does one thing outside first person: a full
push while standing enters it. A modern third-person game turns and tilts
the camera on the right stick and swings it back behind the player once
the stick is left alone. The spike proved the turn works through the
solver's own eye state; this change makes it a finished, opt-in mod.

## What changes
- `src/mods/orbit_cam.c`: the `orbit_cam` mod over the toolkit's mod API
  (v4 hooks, v3 descriptor). Off by default; off, its hooks are not called
  and the wrapper below runs the exec stock.
  - Settings (Mods page, `[mods]` in the config, all live): enable
    (`RECOMP_ORBIT_CAM`), turn speed 180 deg/s, tilt speed 90 deg/s,
    invert turn, invert tilt, radial dead zone 0.15, tilt on, recentre
    `follow` / `hold` / `return`, recentre delay 1.0 s, recentre speed
    120 deg/s, first-person button `r3` (`l3`, `back`, `white`, `black`, or
    `stick` for the stock full push).
  - Controls: `look` (info: the right stick), and two rebindable actions
    with no default binding, `fpv` (first person) and `recentre`.
- `src/mods/orbit_cam_logic.c`: the maths with no guest memory (dead zone,
  turn, tilt, recentre, the eye's tilt), and `tests/orbit_cam_test.c`, ctest
  `orbit_cam`.
- `game.toml [mods] hook_functions`: the chase solver `0xA5B60` and its
  pose helper `0xA3360`; `config/hook_functions.json` regenerated.
- `src/recomp_manual.c`: two wrappers. readInput (`sub_000659C0`) calls
  `xbox_mod_frame` once a logic tick; the CPlayer exec (`sub_00080340`)
  calls the mod's first-person helpers around the generated body.
- `src/main.c`: registers the mod table before `xbox_enhance_init`.
- `src/env/recomp_env_game.h`, `docs/env.md`: the one key
  `RECOMP_ORBIT_CAM`, replacing the spike's five.
- `packaging/config.default.toml`: the `[mods]` keys, commented.

## Out of scope
- Grind, wall-ride, lock-on, graffiti, region, talk and first-person
  cameras: they keep their stock behaviour (design.md).
- Mouse look on the PC (the tracker item's input layer would carry it).
- A free (non-string) follow camera: the stock drag stays under the mod.
- Steering relative to the turned camera beyond what the game already
  does (it steers relative to the camera's yaw, so it follows the turn).
