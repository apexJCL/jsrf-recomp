# Design

v1's design (`openspec/changes/jsrf-orbit-cam/design.md`) still holds for
the turn, the tilt, the first-person button, the time step and the dormant
path. This change adds three things on top of it.

## What the game does (RE)

### Steering
- `sub_000A76E0` is SomePlayerState's update (ecx the state; CPlayer's
  parent at `CPlayer+0x24`). It finds the camera with
  `sub_000128C0([state+0x8D8])` and the pad slot at `[state+0x8AC]`
  (-1: none). The pad is `[0x215770 + slot*4]`, its record
  `0x251DE0 + pad*0x40`: `+0x34` the left stick's angle, `+0x38` its
  dead-zoned magnitude, a float that is 0 when released.
- The steering direction is the stick's angle plus the camera's yaw,
  `cam+0x228` (a 16-bit turn, `0x10000` a full one, written by
  `sub_000A28B0`); the differences go through `sub_0004A7F0` (a wrapped
  16-bit difference).
- The game has a held yaw of its own for camera cuts: while `cam+0x238` is
  set the update keeps the last direction (`cam+0x234`) instead, until the
  stick turns about 20 degrees or the camera comes within about 20 of it.
- So swapping `cam+0x228` for the update's length, and putting it back
  after, changes what the skater steers against and nothing else: the
  update does not write the yaw.

### The move
- `CPlayer+0xE50` is the action state. A Metal probe over the dogenzaka
  and dogenzaka-corn replays (`runs/orbit-cam-v2/probe1.tsv`,
  `probe2.tsv`, mod build not committed) saw 0 (standing), 1 (skating),
  2 (air) and 3 (grinding, camera mode 5), with the camera in mode 3 for
  0, 1 and 2.
- From the code only: 4 is the wall ride (camera mode 4), and 6 is the air
  after a launch off a surface steeper than 60 degrees
  (`sub_00099B80` tests the surface's `+0xA84` and enters 6 through
  `sub_000996A0`), the vert air. Neither came up in either replay: the
  vert and wall-ride framing are unverified at runtime (task 2.2, a
  follow-up item).
- The grind (mode 5) and wall-ride (mode 4) cameras pose through
  `sub_000A35E0` and `sub_000A3890`, with the same arguments as the default
  pose helper `sub_000A3360` (out eye, out target; `ret 8`).
- Plain air on the replays fell at up to 83 and 140 units/s. Both routes
  are flat: no grounded tick had a slope, so the slope follow is checked
  by the ctest only.

## Held steering
- A pre hook on `0xA76E0` swaps in the held yaw (`orbit_steer_step`) and
  the post puts the camera's back (unless something else wrote it). It
  acts only for the player the chase solver followed this tick or the
  last (rivals run the same update with no camera of their own), only in
  mode 3, and never while the stock latch is set: the game already holds
  its own direction across cuts there, and its release test reads the
  yaw. The latch or another mode also drops the held push: the solver's
  pre drops it whenever its camera is not the chase one (a grind, a wall
  ride, lock-on, talk), since the update stops looking then and a push
  held through a rail would come back steering against the view from
  before it. A different player state (a character switch) starts a new
  push too.
- Only the outermost update swaps (a depth count across pre and post). If
  the player's update ever reached a rival's inside it, the inner pre
  would otherwise clear the record and the outer post would leave the
  held yaw on the camera. No direct callee calls `0xA76E0`; the transitive
  ones are unchecked, so the guard is cheap insurance. A toggle between a
  pre and its post puts the yaw back and resets the count.
- The 16-bit conversions are pure functions in `orbit_cam_logic.c`
  (`orbit_yaw16_rad`, `orbit_yaw16_put`), tested at the wrap and for the
  upper bits.
- "Pushed" is the game's own magnitude: 0 inside the game's dead zone. A
  new push takes the camera's yaw at that tick.
- The held yaw catches up with the camera's, at `steering_catch_up`
  deg/s, only once the camera is auto again: the right stick idle for the
  delay, scaled by the fade's weight (1 in hold mode, which has no auto
  swing). Why:
  - While the player orbits, steering must not follow the view: that is
    the point of holding it.
  - Once the camera is back to auto it swings behind the actual travel. A
    rail, a wall or a bump can change the travel during a long push, and
    without a catch-up the stick would steer against a view that no longer
    exists for as long as the push lasts.
  - The catch-up is gradual, so the stick becomes camera-relative again
    without a jump in the skater's line. 0 turns it off (a push holds its
    view until released).
- `steering = camera` is the stock behaviour.

## Fade back to auto
- After the delay, the auto camera's rate is the recentre speed times a
  weight that runs from 0 to 1 over `recentre_fade` seconds, a smoothstep,
  so the swing starts and reaches its rate without a jolt. Over the fade
  it covers half the distance the full rate would. 0 keeps v1's swing at
  once.
- The three modes stay: they say what the auto camera does (swing behind
  the travel, nothing, or undo the stick's turn); the fade says how it
  takes over. The stick resets the fade. In follow mode, standing still
  holds the camera and resets the fade too, so skating off starts the
  swing from rest instead of at a full rate. The `recentre` action runs at
  the full rate at once, as before: it was asked for.

## Per-move framing
- One pre and post hook pair serves all three pose helpers. The pre keeps
  the camera and the two out pointers; the post moves the desired eye the
  helper wrote. The pointers are read in the pre: the grind helper stores
  floats in its own argument slots, and the first mod-on smoke, reading
  them in the post, faulted on one as a pointer.
- Each tick the solver's pre (every mode) reads the move and eases a weight
  per part toward on or off, at a constant speed over `move_blend`
  seconds, so a grind into a wall ride trades one framing for the other
  instead of cutting:
  - grind: camera mode 5. The eye rises by `grind_height`.
  - wall ride: camera mode 4. The eye turns about the target in the
    ground plane by up to `wall_look`, toward the ground travel (the
    player's move between two ticks). The wall is beside the travel, so
    looking toward the travel looks along the wall and off it; the turn
    never passes the travel. A negative setting turns the view the other
    way, onto the wall. Using the travel avoids needing the wall's side,
    which the camera does not keep in a field we read.
  - vert descend: action state 6. The fall speed (down per tick over
    `ORBIT_DT`) is eased and scaled to 0..1 at 120 units/s; the eye pulls
    back by `descend_pull` and rises by `descend_tilt` (looks down at the
    landing) times that amount, so it builds as the speed drops away from
    the lip and the skater falls faster.
  - slope: mode 3 on the ground (states 0 and 1). The slope is the rise
    over the ground covered between ticks (moves under 0.05 units keep the
    last reading; capped at 45 degrees), eased. The view tilts with
    `slope_follow` of its angle, times the cosine between the direction
    it was measured along and the view: the eye drops to look up a hill
    and rises to look down one, a hill across the view does not tilt it,
    and a camera facing the skater tilts the other way.
  - The reading (`orbit_slope_step`) skips the first ground tick after
    the air, whose rise still holds the fall, and takes a reading more
    than 15 degrees off the last only when the next tick agrees: a kerb
    or a step is one tick, a real change of slope is not.
- The tilts add to the stick's tilt in one `orbit_tilt_eye` call, so the
  +-80 degree cap holds for the sum. The game's cast against the world
  still runs after the pose, so a framed eye still stays out of walls.
- With every framing setting at 0 the framing reads nothing and the poses
  outside mode 3 stay the game's. All are 0 by default: the user picks
  them in the hands-on (task 2.1).

## Stock behaviour
Off (the default, and every golden), the five slots cost one load and a
branch per call; the game runs stock. The Metal goldens with the mod off
pass on this build.
