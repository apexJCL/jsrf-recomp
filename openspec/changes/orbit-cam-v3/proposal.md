# orbit-cam-v3

## Why
The tracker item, after the hands-on of v2 (orbit-cam-v2). The user:
"When moving, the camera does not pan 360. Also when NOT moving the
camera, it swings too fast and it's dizzy". Two causes, both in how the
mod sits on the stock string camera:
- The turn is added each tick on top of an eye the string has just dragged
  back behind the player. At a skate the drag is about as fast as a full
  stick push (155 against 180 deg/s with the eye at the side), so the turn
  stalls short of the side and never goes round.
- Once the stick is let go, v2's follow swing (120 deg/s) runs with the
  drag on top of it, up to 2.7 degrees a tick (160 deg/s), and the drag
  acts through the delay too, so the view swings away at once.

Bomb Rush Cyberfunk's camera goes all the way round while skating, holds
where it was left, and drifts back behind the skater slowly. This change
takes that behaviour from how it plays; no code or asset of that game is
used or looked at.

## What changes
- **The hold.** While the stick is held, through the recentre delay and
  through the hand-back, the mod owns the eye's azimuth about the player:
  each solver tick it puts back the azimuth it set the tick before, then
  adds the stick's turn. The stock distance, height and world cast stay
  the game's. It gives the azimuth back to the string once the eye is
  where the auto camera aims (behind the travel in follow, the stock
  camera in return), at the delay in hold mode, and on a cut, a teleport
  or a new player.
- **A gentle hand-back.** The swing ends in an ease-out (0.4 s time
  constant, the string's own at a skate), so it lands behind the skater
  with no step into the stock drag. The `recentre` action keeps a prompt
  rate of its own (180 deg/s).
- New defaults: `recentre_delay` 2 s (was 1), `recentre_fade` 1 s (0.6),
  `recentre_speed` 60 deg/s (120). design.md says why.
- `orbit_cam_logic.c`: `orbit_tick` (the hold) and the ease-out, with
  ctest cases that run the string camera's drag in a simulator.
- The mod's version is 3. `packaging/config.default.toml`, `docs/env.md`.

## Stock behaviour
The mod stays off by default; off, its hooks return at once and the game
is stock (every golden). No hook slot changes, so gen is unchanged.

## Out of scope
- The stock string's stiffness after the hand-back (a sharp turn still
  swings the view at the string's rate; follow-up if the hands-on asks).
- Mouse look, a measured time step.
