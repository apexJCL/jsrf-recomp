# Design

## The chase camera (mode 3)
- `sub_000A5B60` is the camera's solver (ecx the camera). By `cam+0x208`
  mode it picks a pose; mode 3, the chase, calls `sub_000A3360(out_eye,
  out_target)` (`ret 8`), eases its state toward that pose, casts from the
  target to the eye against the world and writes the view eye (`+0x20C`).
- `sub_000A3360` takes the eye's ground direction from the solver's eye
  state (`cam+0x1E4..0x1EC`) around the player (`CPlayer+0xCA4`, the
  camera's parent at `+0x24`) and fixes only the distance (33..38) and the
  height. That is the string: the eye stays where it was, pulled to the
  distance.
- Steering adds the stick's angle to the camera's yaw, so a turned camera
  steers as the stock camera does.

## The mod
- **Turn.** A pre hook on the solver turns the eye state about the player
  by the step's yaw. The pose, the cast and the steering then follow, and
  the turn holds until the string drag or the recentre moves it.
- **Tilt.** A pre and post hook on the pose helper: the post tilts the
  desired eye about the desired target in their vertical plane, keeping
  the distance and the ground direction. The helper reads only the eye
  state's ground direction, so the tilt is applied again each tick and
  never builds up; the game's cast still keeps the eye out of walls.
  Range: 25 degrees down to 45 up from the stock elevation, never past
  80 degrees from level.
- **Recentre** (`orbit_cam_logic.c`): the stick always wins. With it left
  alone for the delay:
  - `follow` (default): while skating (6 units/s or more) the eye swings
    behind the travel at the recentre speed, scaled by the ground speed up
    to 90 units/s (a plain skate measured 94-97), so a slow roll does not
    whip the view round; standing, the camera holds.
  - `hold`: the camera stays; only the stock drag moves it.
  - `return`: the mod's own turn is undone the short way round, moving or
    not, which leaves the stock string camera.
  - Every recentre also levels the tilt. The `recentre` action does the
    same at once, at the full rate, in any mode.
  - The mod's turn (`orbit_state.yaw`) is the stick's turn only. A follow
    swing behind the travel is not counted in it: it does what the stock
    drag does, and counting it made a later standing recentre undo it
    and swing the view away from behind (review 1). Once follow has the
    eye within a degree of behind, the turn is cleared: nothing of the
    stick's is left to undo.
  - The action's recentre ends once its aim is within a degree and the
    tilt is level, or after a full turn's time at the recentre speed
    (360 / speed seconds). The string drag nudges the eye every tick and a
    curving player keeps the aim moving, so an exact finish may never
    come; without the end the action left hold mode following until the
    stick moved again (review 1).
  - The `recentre` action has no default binding: every pad button
    already has a stock use while skating, and r3, the usual recentre in
    modern games, is first person here. Its help says so.
- **First person.** The CPlayer exec reads the stick outside first person
  only to enter it (`0x80B12-0x80BA1`, a full push while standing). The
  wrapper's pre hides the dead-zoned stick (`SomePlayerState+0x8C8/0x8CC`)
  and its post puts it back, then toggles the first-person flag
  (`+0xF18`) on the chosen button while standing (`+0xF1C`). It enters
  only for the player the chase solver followed this tick or the last:
  rivals run the same exec with no camera of their own. First person's
  own look (`sub_000A49C0`) reads the stick later in the frame, after it
  is back.
- The pressed bit lasts the whole tick, so the toggle runs at most once a
  tick (`orbit_once`): a second exec in the same tick (catch-up acts)
  would otherwise enter first person and leave it again. The hidden stick
  is kept in the wrapper's own frame, not in the mod, because the exec can
  run another CPlayer's exec inside it (the ICALL at `0x80AF6`).
- First person opens as stock opens it: the tilt is not levelled on
  entry, so a tilted camera opens first person looking up or down as the
  camera did. The user's decision, 2026-11-08: leave first person at its
  default behaviour.
- Leaving mode 3 for a solver mode drops the turn and the tilt. First
  person does not run the solver, so the orbit is kept across it.

## The time step
`ORBIT_DT` is a fixed 1/60 s per solver call, not a measured time. The
turn, the tilt, the recentre and the ground speed (the player's move
between two calls over `ORBIT_DT`) all assume one chase-solver call per
60 Hz logic tick, for the one chase camera. The speeds are game time, so
a slowed host turns slower with the game, as the stock camera does.

What confirms it: a probe build (review 1, not committed) counted the
solver calls between two `xbox_mod_frame` ticks with the mod on, over the
Metal dogenzaka and dogenzaka-corn replays (`runs/jsrf-orbit-cam-review1/
probe-on/`). In the stage every tick had exactly one call (in mode 3 or
another of the stage's camera modes), and never two (dogenzaka: 4339
ticks with one call, 2861 with none, before the stage and in menus;
dogenzaka-corn: 2644 and 2156). The ticks kept pace with the flips at
60 a second (tick 7199 by flip 7454, tick 4799 by flip 4829; the few
flips over are the boot, before the first readInput). A plain skate also read 94-97 units/s
in the hand check, steady across the stage.

Where it would be wrong: a scene whose logic runs at 30 ticks (the turn
and the recentre at half speed, the ground speed doubled), or a second
mode-3 camera solved in the same tick (the turn applied twice; the
second call reads a ground speed of 0, so follow stops). No such scene
was seen in the probe, the hand check or the goldens, but not every
stage was played (the attract and the replays were not probed). If one
shows, dt can come from the `s_tick` delta between calls
(`xbox_mod_frame` ticks), with the ground speed kept from the call that
moved; that is a follow-up, not part of this change.

## Why the exec is a wrapper, not a hook
The CLI's hooks check refuses `0x80340`: the analysis gives
`sub_00080320`, a 0x1C-byte destructor ending in `ret 4` at `0x8033B`, an
extent running past it (a tail-jump alias to `0x827B0`), so a hook slot
there could miss runs. The wrapper is plain code that runs the generated
body; the mod's helpers return at once while it is off.

## Why the frame runs from readInput
The toolkit's mods run from `xbox_mod_frame`, once per guest frame on the
logic thread. readInput is the one call each pass of the main loop makes
(`sub_00013F80`: from IdleSub before the acts, or alone while the loop
idles), and after it the pad record (`0x251EE0`) is this tick's. A hook
cannot carry it: hooks are not called while every mod is off, and the
frame must still run for the Mods page to turn one on.

## The pad record
readInput copies the active pad's record to `0x251EE0` each tick: `+0x08`
the buttons pressed this tick (r3 `0x800`, l3 `0x400`, back `0x2`, white
`0x80`, black `0x10`), `+0x1C` and `+0x24` the right stick as floats, the
raw axes times 1/32768 before any dead zone. The hand check showed x right
positive and y down positive.

Seen from above the game's x/z plane is left-handed: the eye going +a in
`atan2(z, x)` turns the view left, so right on the stick is a negative
turn. The logic works in `atan2(z, x)` and the game layer flips both axes.

## Stock behaviour
Off (the default, and every golden), the hook slots cost one load and a
branch per call and the exec wrapper one call; the game runs stock. Off
after on leaves the eye where it was, which the string camera then drags
behind as stock does.
