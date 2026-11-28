# Design

v1's design (`openspec/changes/jsrf-orbit-cam/design.md`) and v2's
(`openspec/changes/orbit-cam-v2/design.md`) still hold for the tilt, the
framing, the steering, the first-person button and the time step. This
change replaces how the turn sits on the stock camera.

## What the game does (RE)
- The chase solver is `sub_000A5B60` (ecx the camera). Its pose helper
  `sub_000A3360` takes only the ground direction of the eye state
  (`cam+0x1E4`) about the player (`CPlayer+0xCA4`); it fixes the distance
  (33 to 38 units) and the height itself.
- The solver then eases the eye state toward that pose along the same
  direction, by 0.2 of the gap a call (`0xA5E9D` on: `(pose - eye) *
  [0x1CB0E8] + eye`; the XBE holds 0.2 there and no generated code writes
  it), and copies it to the view eye (`cam+0x20C`). The world cast writes
  only `+0x20C`.
- Nothing in the solver turns the eye state about the player. So the
  string's drag is the player's own move between two solver calls: the eye
  stays where it was while the player moves on, and the new direction from
  the player is the drag. Nothing re-applies it after the mod's pre, so a
  direction the pre writes holds through the call.
- A camera cut sets `[player+0xE5C]`: after the pose `sub_000A32B0`
  re-places the eye, and the solver clears the flag (`0xA5E06`).
- The size of the drag: at 95 units/s with the eye 35 units out at the
  side it is about 155 deg/s, nearly a full push of the stick (180 deg/s).
  So v1 and v2, which turned the eye after the drag, could not get much
  past the side while skating; the ctest measures under 150 degrees for a
  2.5 s full push, where the hold gives 450.
- In v2's hand-back the follow swing (120 deg/s) ran with the drag on top
  of it: the simulator peaks at 2.7 degrees a tick (162 deg/s), and the
  drag was already moving the view during the delay. That is the dizzy
  swing.

## The hold (`orbit_tick`)
- `struct orbit_hold` keeps the azimuth the mod set, the eye's ground
  distance and the player's position at the last tick, plus a shadow stock
  azimuth: the string run on the mod's record of where the stock eye
  would be (the eye stays put, the player moves, the new direction is the
  stock one).
- Each tick while held, the pre writes the eye state at the held azimuth,
  then applies the step's turn. The stick's turn is the same at any speed,
  and the auto swing is the only other thing that moves the eye.
- The distance is the longer of two: the eye state to the player now, and
  to the player's position at the last tick (the one the solver left).
  The drag has a radial part, and the solver's ease makes up only 0.2 of
  it a call:
  - in front, the skater rides at the eye by `v * dt` a tick; from the
    player now the eye would settle at `35 - v * dt * 0.8 / 0.2`, about 29
    units at a skate and 22 at a boost (review finding 2). From the last
    position the eye stays at the pose's distance;
  - behind, the stock string trails by the same move, at
    `35 + v * dt * 0.8 / 0.2`, about 41 units at a skate and 48 at a boost.
    From the last position the hold would pull the eye in by up to 13 units
    at every stick touch, and the string would push it back out at every
    hand-back (review round 2, R2-1). From the player now the trail is
    kept;
  - at the side the two agree, so the longer one is continuous in the
    angle.
  The simulator in the ctest eases by 0.2 as the solver does, and the
  ctest checks the distance both in front and behind at a boost.
- `orbit_state.yaw` is the held azimuth minus the shadow stock one, so the
  `return` mode undoes exactly the turn from where the stock camera would
  be, not from where it was when the stick was let go.
- A stick turn or the `recentre` action takes the hold. It is given back
  to the string, on a tick the stick is idle (with a delay of 0 a pushed
  tick would otherwise count as past the delay; review finding 1), when:
  - follow: the eye is within 1 degree of behind the travel while moving,
    and only there. The shadow stock azimuth can cross the eye on the way
    (a sharp turn mid hand-back swings it at the string's rate, up to about
    155 deg/s at the side); a release there would hand the view from the
    mod's rate to the string's (review finding 3). Behind the travel the
    string drags by nothing, so the rates agree;
  - return: the eye is within 1 degree of the shadow stock azimuth. The
    ease-out trails a moving aim by its step times `settle / dt`, so within
    1 degree the shadow is moving under 0.05 degrees a tick: the rates
    agree there too;
  - hold: the delay runs out (hold means the stock camera takes it back);
  - always: a teleport (over 20 units a tick), another player, a cut
    (`+0xE5C`, the game places the eye itself), the toggle or another
    camera mode (`drop_turn`).
- After the hold is given back the auto swing does not start again on its
  own; only the stick or the action take the hold. The swing therefore
  never runs together with the drag.
- At the release the string's drag on an eye behind the travel is nil, and
  the ease-out has slowed the swing to the string's own rate, so the
  hand-over has no step (the ctest checks the drag stays under 0.05
  degrees a tick and only falls after the release).
- Steering (`orbit_steer_step`): unchanged. It reads the camera yaw the
  game derives from the eye, which the hold sets, and its catch-up still
  starts once the camera is auto again (idle past the delay, scaled by the
  fade's weight). With the longer delay the held direction holds 2 s
  instead of 1.

## Near 180 degrees
With the eye about opposite its aim (a camera turned to the front, then
let go), the short way round flips side with a little noise: the travel is
a one-tick move, and the shadow is a model. The swing keeps the side it
took once the gap is past 170 degrees, until it is under 160 again, the
stick moves, a tick has no swing (hold mode's delay, follow standing) or
`orbit_reset` runs (review finding 5, round 2 R2-2). The swing behind the
travel and the one that undoes the turn keep a side each: their gaps step
with opposite signs, and the action passes from one to the other when the
player stops or skates off.

## On a curve
The ease-out chases a turning travel with a steady lag of the turn rate
times `settle`, so on a curve faster than about 2.5 deg/s follow stays more
than 1 degree off behind and keeps the hold until a straight stretch
(review finding 4). Nothing jolts: the stock string trails a curve by the
turn rate times `r / v`, about the same lag at a skate, so the view keeps
one lag whichever has the eye (the ctest checks it at 30 deg/s). The longer
hold matters only for the shadow, which is a model and drifts from the
game's eye the longer it runs; return mode is the one that reads it.

## The hand-back and its numbers
The swing after the delay is the recentre speed times the fade's
smoothstep weight, then an ease-out: the step is at most the gap times
`dt / settle`. Far from its aim the rate is the speed; within
`speed * settle` (24 degrees at the defaults) it closes the gap
exponentially.
- `recentre_delay` 2 s (was 1): time to look at a wall, a rival or a gap
  while skating past it, as the user's "BRC-like" asks; 1 s took the view
  away mid-look.
- `recentre_fade` 1 s (was 0.6): the swing builds to its speed in 1 s, a
  peak acceleration of 1.5 x 60 = 90 deg/s^2, which reads as a drift
  rather than a start.
- `recentre_speed` 60 deg/s (was 120): a 90 degree hand-back takes about
  3 s, a 180 degree one about 4.5 s. The ctest's peak is 1 degree a tick.
- `settle` 0.4 s (a constant, `ORBIT_SETTLE`): the string's own time
  constant at a skate is the distance over the speed, 35 / 95 = 0.37 s, so
  the swing lands at the rate the string would have taken it at.
- The `recentre` action runs at 180 deg/s (`ORBIT_ACTION_SPEED`) with no
  ease-out: it was asked for, and 60 deg/s would make it feel broken. Its
  timeout is computed at that rate.
- The settings keep their ranges, so a player can go back to v2's numbers.

## Hold mode
After the delay the hold ends and the stock string takes the eye back, at
the string's rate: from still to up to 155 deg/s in one tick with the eye
at the side (review finding 6). That is what hold means (the stock camera,
untouched once the delay is through); `follow` and `return` are the gentle
modes, and the hands-on (task 2.1) looks at whether hold needs a fade of
its own. The stick's tilt also stays in hold mode (it has no auto camera
to level it); the menu and the default config say both.

## Stock behaviour
Off (the default, and every golden) the solver's pre returns before any of
this; no hook slot or seed changes, so gen is the same as main's.
