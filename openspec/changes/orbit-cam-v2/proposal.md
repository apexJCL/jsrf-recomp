# orbit-cam-v2

## Why
The tracker item, after the first hands-on of `orbit_cam` (jsrf-orbit-cam,
The tracker item). Three things set v1 apart from a modern skate camera:
- Steering follows the camera. JSRF steers against the camera's yaw, so
  turning the camera mid-push turns the skater with it. A modern game keeps
  the direction a push began in until the stick is let go.
- The recentre starts at its full rate the moment the delay runs out, a
  visible snap from still to swinging.
- Every move frames the same: grinds, wall rides, vert falls and slopes all
  get the stock framing.

Bomb Rush Cyberfunk's camera settings name the behaviours a skate camera
of this kind offers (held steering, a fade back to the auto camera,
per-move framing). This change takes those ideas from the settings'
descriptions alone; no code or asset of that game is used or looked at.

## What changes
- **Held steering.** While the left stick stays pushed, the skater steers
  against the camera yaw from when the push began; a new push takes the
  view it starts in. Once the camera is auto again the held direction
  catches up with the view at a set rate (design.md says why).
- **Fade back to auto.** After the recentre delay the auto camera's rate is
  weighted by a smoothstep over the fade time, so the hand-back starts
  still and builds to the recentre speed. The `follow`, `hold` and `return`
  modes stay; each now uses the fade.
- **Per-move framing**, each part with its own setting, all off by default:
  grind height, wall-ride look (toward or away from the wall), vert
  descend pull-back and look-down as the fall speeds up, slope follow, and
  a blend time for every move's framing to come and go.
- `game.toml [mods] hook_functions`: three new slots, the grind pose
  helper `0xA35E0`, the wall-ride pose helper `0xA3890` and the player
  state's update `0xA76E0` (the steering); `config/hook_functions.json`
  regenerated.
- Settings (Mods page, `[mods]` in the config, all live):
  `recentre_fade` 0.6 s, `steering` `held`/`camera`, `steering_catch_up`
  45 deg/s, `grind_height` 0, `wall_look` 0, `descend_pull` 0,
  `descend_tilt` 0, `slope_follow` 0, `move_blend` 0.3 s.
- `orbit_cam_logic.c`: the fade, the held steering and the framing, with
  ctest cases in `tests/orbit_cam_test.c`.
- `packaging/config.default.toml`, `docs/env.md`: the new keys.

## Stock behaviour
The mod stays off by default; off, none of its hooks run and the game is
stock (every golden). With the mod on and every framing setting at 0, the
poses are the game's own outside mode 3.

## Out of scope
- A measured time step (still `ORBIT_DT`, as v1's design says).
- Framing for lock-on, graffiti, regions, talk and first person.
- Mouse look.
