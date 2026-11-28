/*
 * orbit_cam.c - the orbit_cam mod (openspec changes jsrf-orbit-cam,
 * orbit-cam-v2, and orbit-cam-v3, the tracker item; the spike was
 * The tracker item): the right stick turns and tilts the chase camera, steering holds
 * the view a push began in, the camera fades back to the auto camera, each
 * move can frame the camera its own way, and first person moves from a stick
 * push to a button.
 *
 * Stock, the right stick does one thing outside first person: a full push
 * while standing still enters it. The chase camera (camera mode 3) is a
 * string camera. Its pose helper (sub_000A3360) takes the eye's ground
 * direction from the solver's eye state (cam+0x1E4) around the player
 * (CPlayer+0xCA4), and fixes only the distance (33..38) and the height. The
 * solver (sub_000A5B60) eases its state toward that pose, casts from the
 * target to the eye against the world and writes the view eye (+0x20C).
 * Steering adds the stick's angle to the camera's yaw, so it stays relative
 * to the camera.
 *
 * So the mod works on five hook slots (game.toml [mods] hook_functions) and
 * one wrapper:
 *
 * - yaw: the solver's pre sets the eye state's direction about the player.
 *   The pose, the collision cast and the steering yaw follow. From a stick
 *   turn through the delay and the hand-back the mod holds that direction
 *   (orbit_tick): each tick it undoes the string's drag, the player's move
 *   since the last tick, so the stick goes all the way round while skating
 *   and the swing back behind is the mod's alone. Once behind, the string
 *   has the eye again (orbit-cam-v3).
 * - pitch: the pose helper's post tilts the desired eye about the desired
 *   target. The helper reads only the ground direction of the eye state,
 *   so the tilt is applied again each tick and never accumulates; the
 *   game's own cast still keeps the eye out of walls and floors.
 * - steering: the player state's update (sub_000A76E0) adds the left
 *   stick's angle to the camera's yaw (cam+0x228). Its pre puts the yaw
 *   from when the push began there and its post puts the camera's back, so
 *   turning the camera mid-push does not turn the skater (orbit_steer_step).
 * - framing: the posts of the default, grind and wall-ride pose helpers
 *   (sub_000A3360, sub_000A35E0, sub_000A3890) move the desired eye per move
 *   (orbit_frame_apply); the solver's pre reads the move each tick.
 * - first person: the CPlayer exec (sub_00080340) is the only reader of the
 *   stick outside first person (0x80B12-0x80BA1). The analysis places its
 *   entry inside sub_00080320's extent, so it cannot take a hook slot; its
 *   wrapper in recomp_manual.c calls orbit_cam_player_pre and _post
 *   instead. The pre hides the stick and the post puts it back, then
 *   toggles the first-person flag (+0xF18) on the chosen button while
 *   standing (+0xF1C), for the player the chase camera follows. First
 *   person's own look (sub_000A49C0) reads the stick later in the frame,
 *   after it is back.
 *
 * The stick's turn and tilt and the held steering are mode 3's only: grind
 * (5), wall-ride (4), lock-on (9), graffiti (13), regions (10), talk (12)
 * and first person (14) keep their cameras, and leaving mode 3 drops the
 * turn and the tilt. The framing, off until a setting asks for it, also
 * moves the grind and wall-ride cameras.
 *
 * Off (the default) the hooks are not called, so the game runs stock. Off
 * after on leaves the eye wherever it was, which the string camera then
 * drags behind as stock does, and a first person entered with the mod is
 * left as the game leaves it, by skating off. Nothing else in guest memory
 * is the mod's.
 *
 * Threads: the hooks and on_frame all run on the game's one logic thread
 * (IdleSub, sub_00013A80, calls readInput and then the acts), so the state
 * below is plain.
 */
#include <stddef.h>
#include <stdint.h>
#include "orbit_cam.h"

#if defined(RECOMP_ENV_HAVE_ENHANCE_KEYS) && defined(__has_include)
#  if __has_include("mod.h")
#    include "mod.h"
/* The newest api member used is hook (v4); actions_arm, action_pressed
 * and on_enable are v2, setting, on_setting and control_action v3. */
#    if XBOX_MOD_API_VERSION >= 4
#      define ORBIT_CAM_MOD 1
#    endif
#  endif
#endif

#ifdef ORBIT_CAM_MOD

#include <math.h>
#include <stdint.h>
#include <string.h>
#include "enhance_menu.h"
#include "orbit_cam_logic.h"

/* ---- Game addresses (NTSC-U 1.0; analysis/disasm) ----
 *
 * The functions are thiscall. */
#define JSRF_CAM_SOLVE     0x000A5B60u  /* chase solver: ecx camera */
#define JSRF_CAM_POSE      0x000A3360u  /* default pose: (out eye*, out target*), ret 8 */
#define JSRF_CAM_POSE_GRIND 0x000A35E0u /* mode 5's pose, the same arguments */
#define JSRF_CAM_POSE_WALL 0x000A3890u  /* mode 4's pose, the same arguments */
#define JSRF_STEER         0x000A76E0u  /* SomePlayerState's update: ecx the state */

/* readInput (sub_000659C0) copies the active pad's record here each tick:
 * +0x08 the buttons pressed this tick, +0x1C and +0x24 the right stick as
 * floats (the raw axes times 1/32768, before any dead zone), x right
 * positive and y down positive (the hand check). */
#define JSRF_PAD           0x00251EE0u
#define JSRF_PAD_PRESSED   0x08u
#define JSRF_PAD_RX        0x1Cu
#define JSRF_PAD_RY        0x24u
/* sub_000A76E0 reads the steering pad's own record: 0x40 bytes a pad from
 * 0x251DE0, the pad from [0x215770 + state+0x8AC * 4] (-1: none). +0x38 is
 * the left stick's dead-zoned magnitude, a float that is 0 released. */
#define JSRF_PADS          0x00251DE0u
#define JSRF_PAD_STRIDE    0x40u
#define JSRF_PAD_LMAG      0x38u
#define JSRF_PAD_OF_SLOT   0x00215770u
#define JSRF_STATE_PAD     0x8ACu

#define JSRF_ACT_PARENT    0x24u        /* getParent (sub_00011BD0): [this+0x24] */
#define JSRF_CAM_MODE      0x208u       /* the camera's mode; 3 is the chase */
#define JSRF_CAM_EYE_STATE 0x1E4u       /* the solver's eye state, x y z */
#define JSRF_CAM_MODE_CHASE 3u
#define JSRF_CAM_MODE_WALL 4u
#define JSRF_CAM_MODE_GRIND 5u
/* The yaw steering adds the stick's angle to (sub_000A28B0 writes it), and
 * the game's own held yaw for cuts: while +0x238 is set sub_000A76E0 keeps
 * the last direction, until the stick turns 20 degrees or the camera comes
 * within 20 of +0x234. Angles are 16-bit turns, 0x10000 a full one. */
#define JSRF_CAM_YAW       0x228u
#define JSRF_CAM_LATCH     0x238u
#define JSRF_PLAYER_POS    0xCA4u       /* x y z */
/* Set for a camera cut: the solver then re-places the eye itself
 * (sub_000A32B0, 0xA5E06) after the pose, and clears it. */
#define JSRF_PLAYER_CUT    0xE5Cu
/* The action state: 0 and 1 on the ground (standing, skating), 2 in the air,
 * 3 grinding, 4 wall-riding, 6 launched off a surface steeper than 60
 * degrees (sub_000996A0 from sub_00099B80's test of +0xA84, the surface's
 * steepness), the vert air. The probe saw 0 to 3 on the
 * Dogenzaka replays; 4 and 6 are from the code only. */
#define JSRF_PLAYER_ACT    0xE50u
#define JSRF_ACT_STAND     0
#define JSRF_ACT_SKATE     1
#define JSRF_ACT_VERT      6
#define JSRF_PLAYER_FPV    0xF18u       /* in first person */
#define JSRF_PLAYER_STILL  0xF1Cu       /* standing still */
#define JSRF_STATE_STICK_X 0x8CCu       /* SomePlayerState (player's parent): the */
#define JSRF_STATE_STICK_Y 0x8C8u       /* dead-zoned right stick, sub_000A76E0 */

/* The game's logic runs at 60 ticks a second, one solver call per tick. */
#define ORBIT_DT (1.0f / 60.0f)
#define DEG(d) ((float)(d) * 3.14159265358979f / 180.0f)

/* Ground speeds, in game units a second, measured on Dogenzaka:
 * standing reads 0 and a plain skate without boost 94-97, so below
 * MOVE_MIN the player stands and follow turns at its full rate from
 * MOVE_REF. A jump of more than TELEPORT in one tick (1200 units/s) is a
 * respawn or a stage load, not travel. */
#define ORBIT_MOVE_MIN 6.0f
#define ORBIT_MOVE_REF 90.0f
#define ORBIT_TELEPORT 20.0f

/* The hand-back's ease-out time constant and the recentre action's rate
 * (design.md, orbit-cam-v3). */
#define ORBIT_SETTLE 0.4f
#define ORBIT_ACTION_SPEED DEG(180)

/* The tilt's range: the eye up to 25 degrees under the stock elevation
 * (looking up at the skyline) and 45 above it (looking down at the
 * street). */
#define ORBIT_PITCH_LO DEG(-25)
#define ORBIT_PITCH_HI DEG(45)

/* The descend framing is full at this fall, units/s: plain air on the
 * Dogenzaka replays fell at up to 83 and 140 (the probe). */
#define ORBIT_DESCEND_REF 120.0f
/* A ground move shorter than this a tick (3 units/s) gives no slope: the
 * reading is noise, so the last one is kept. The slope is capped. */
#define ORBIT_SLOPE_MIN_MOVE 0.05f
#define ORBIT_SLOPE_MAX DEG(45)
/* A reading that moves more than this in one tick waits for the next. */
#define ORBIT_SLOPE_JUMP DEG(15)

enum {
    SET_ENABLE, SET_SPEED_X, SET_SPEED_Y, SET_INVERT_X, SET_INVERT_Y,
    SET_DEAD_ZONE, SET_PITCH, SET_RECENTRE, SET_DELAY, SET_FADE, SET_RECENTRE_SPEED,
    SET_STEER, SET_STEER_EASE, SET_GRIND_HEIGHT, SET_WALL_LOOK, SET_DESCEND_PULL,
    SET_DESCEND_TILT, SET_SLOPE, SET_BLEND, SET_FPV, SET_N
};
enum { CTL_LOOK, CTL_FPV, CTL_RECENTRE, CTL_N };

static const char *const k_offon[] = { "off", "on", NULL };
static const char *const k_recentre[] = { "follow", "hold", "return", NULL };
static const char *const k_steer[] = { "held", "camera", NULL };
/* The first-person toggle, with readInput's button bits; "stick" keeps the
 * stock entry on a full push while standing. */
static const char *const k_fpv[] = { "r3", "l3", "back", "white", "black", "stick", NULL };
static const uint32_t k_fpv_mask[] = { 0x800, 0x400, 0x2, 0x80, 0x10, 0 };

static const struct xbox_mod_setting k_set[SET_N] = {
    /* name, key, env, aliases, label, help, unit, kind, live, flags,
     * def, lo, hi, step, choices */
    [SET_ENABLE] = { "enable", NULL, "RECOMP_ORBIT_CAM", NULL, "Orbit camera",
      "The right stick turns and tilts the camera while skating, and first person moves "
      "to a button.",
      NULL, XBOX_SET_ENUM, ENHANCE_LIVE, XBOX_SET_ENABLE, 0, 0, 0, 0, k_offon },
    [SET_SPEED_X] = { "speed_x", NULL, NULL, NULL, "Turn speed",
      "How fast the camera turns at a full push.",
      "deg/s", XBOX_SET_FLOAT, ENHANCE_LIVE, 0, 180, 30, 540, 10, NULL },
    [SET_SPEED_Y] = { "speed_y", NULL, NULL, NULL, "Tilt speed",
      "How fast the camera tilts at a full push.",
      "deg/s", XBOX_SET_FLOAT, ENHANCE_LIVE, 0, 90, 15, 360, 5, NULL },
    [SET_INVERT_X] = { "invert_x", NULL, NULL, NULL, "Invert turn",
      "Pushing right turns the view left.",
      NULL, XBOX_SET_BOOL, ENHANCE_LIVE, 0, 0, 0, 1, 1, NULL },
    [SET_INVERT_Y] = { "invert_y", NULL, NULL, NULL, "Invert tilt",
      "Pushing up looks down, as on a flight stick.",
      NULL, XBOX_SET_BOOL, ENHANCE_LIVE, 0, 0, 0, 1, 1, NULL },
    [SET_DEAD_ZONE] = { "dead_zone", NULL, NULL, NULL, "Dead zone",
      "How far the stick moves before the camera does. Raise it if the camera drifts.",
      NULL, XBOX_SET_FLOAT, ENHANCE_LIVE, 0, 0.15, 0, 0.5, 0.01, NULL },
    [SET_PITCH] = { "pitch", NULL, NULL, NULL, "Tilt",
      "Up and down on the stick tilt the camera. Off keeps the stock height.",
      NULL, XBOX_SET_BOOL, ENHANCE_LIVE, 0, 1, 0, 1, 1, NULL },
    [SET_RECENTRE] = { "recentre", NULL, NULL, NULL, "Recentre",
      "follow: the camera stays where you put it, even while you skate, and swings "
      "gently behind you once the stick is left alone for the delay; on a winding "
      "line it keeps trailing you itself. hold: it stays for the delay, then the "
      "stock camera takes it back at its own rate, which is quick from the side; "
      "the tilt stays until you move it. return: it goes back to where the stock "
      "camera would be after the delay.",
      NULL, XBOX_SET_ENUM, ENHANCE_LIVE, 0, 0, 0, 0, 0, k_recentre },
    [SET_DELAY] = { "recentre_delay", NULL, NULL, NULL, "Recentre after",
      "How long the stick is left alone before the camera recentres.",
      "s", XBOX_SET_FLOAT, ENHANCE_LIVE, 0, 2.0, 0, 5, 0.1, NULL },
    [SET_FADE] = { "recentre_fade", NULL, NULL, NULL, "Fade back over",
      "After the delay, how long the hand-back to the auto camera takes: it starts "
      "slow and builds up to the recentre speed. 0 swings at the full speed at once.",
      "s", XBOX_SET_FLOAT, ENHANCE_LIVE, 0, 1.0, 0, 3, 0.1, NULL },
    [SET_RECENTRE_SPEED] = { "recentre_speed", NULL, NULL, NULL, "Recentre speed",
      "How fast the camera swings back once the fade is through. It slows into place "
      "at the end.",
      "deg/s", XBOX_SET_FLOAT, ENHANCE_LIVE, 0, 60, 30, 360, 10, NULL },
    [SET_STEER] = { "steering", NULL, NULL, NULL, "Steering",
      "held: while the left stick stays pushed you keep steering against the view "
      "the push began in, so turning the camera does not turn you; let go and push "
      "again to steer against the new view. camera: stock, always against the view "
      "now.",
      NULL, XBOX_SET_ENUM, ENHANCE_LIVE, 0, 0, 0, 0, 0, k_steer },
    [SET_STEER_EASE] = { "steering_catch_up", NULL, NULL, NULL, "Steering catch-up",
      "Once the camera is back to auto, how fast a held push's direction follows "
      "the view again, so a long push never steers against an old one. 0 never.",
      "deg/s", XBOX_SET_FLOAT, ENHANCE_LIVE, 0, 45, 0, 180, 5, NULL },
    [SET_GRIND_HEIGHT] = { "grind_height", NULL, NULL, NULL, "Grind height",
      "Raises (or lowers) the camera while grinding a rail. 0 is stock.",
      "units", XBOX_SET_FLOAT, ENHANCE_LIVE, 0, 0, -10, 20, 1, NULL },
    [SET_WALL_LOOK] = { "wall_look", NULL, NULL, NULL, "Wall-ride look",
      "Turns the view on a wall ride: up turns it along the wall toward where you "
      "are going, away from the wall; down turns it onto the wall. 0 is stock.",
      "deg", XBOX_SET_FLOAT, ENHANCE_LIVE, 0, 0, -45, 45, 5, NULL },
    [SET_DESCEND_PULL] = { "descend_pull", NULL, NULL, NULL, "Vert descend pull-back",
      "Coming down off a vert ramp, the camera pulls back by this much as the fall "
      "gets faster. 0 is stock.",
      "units", XBOX_SET_FLOAT, ENHANCE_LIVE, 0, 0, 0, 30, 1, NULL },
    [SET_DESCEND_TILT] = { "descend_tilt", NULL, NULL, NULL, "Vert descend look-down",
      "Coming down off a vert ramp, the camera rises to look down at the landing by "
      "this much as the fall gets faster. 0 is stock.",
      "deg", XBOX_SET_FLOAT, ENHANCE_LIVE, 0, 0, 0, 40, 5, NULL },
    [SET_SLOPE] = { "slope_follow", NULL, NULL, NULL, "Follow the slope",
      "How much of a slope the camera tilts with while skating it: it drops to look "
      "up a hill and rises to look down one. 0 is stock, 1 the slope's full angle.",
      NULL, XBOX_SET_FLOAT, ENHANCE_LIVE, 0, 0, 0, 1, 0.05, NULL },
    [SET_BLEND] = { "move_blend", NULL, NULL, NULL, "Move blend",
      "How long a move's framing takes to blend in or out when you start or end a "
      "grind, a wall ride, a vert fall or a slope.",
      "s", XBOX_SET_FLOAT, ENHANCE_LIVE, 0, 0.3, 0, 2, 0.05, NULL },
    [SET_FPV] = { "fpv_button", NULL, NULL, NULL, "First person on",
      "The pad button that enters and leaves first person while standing still. stick "
      "keeps the stock full push, which the orbit also uses.",
      NULL, XBOX_SET_ENUM, ENHANCE_LIVE, 0, 0, 0, 0, 0, k_fpv },
};

static const struct xbox_mod_control k_ctl[CTL_N] = {
    /* id, label, help, when, kind, defaults, aliases, env */
    [CTL_LOOK] = { "look", "Right stick: turn and tilt the camera", NULL, "while skating",
                   XBOX_CTL_INFO, NULL, NULL, NULL },
    [CTL_FPV] = { "fpv", "First person",
                  "Enters or leaves first person while standing still, as the button does.",
                  NULL, XBOX_CTL_ACTION, NULL, NULL, NULL },
    /* No default binding: every pad button already has a stock use while
     * skating, and r3, the usual recentre, is first person here. */
    [CTL_RECENTRE] = { "recentre", "Recentre the camera",
                       "Swings the camera behind you now, and levels it. Unbound until you "
                       "bind it.", NULL,
                       XBOX_CTL_ACTION, NULL, NULL, NULL },
};

static const struct xbox_mod_desc k_desc = {
    XBOX_MOD_DESC_VERSION, sizeof k_desc, "Orbit camera",
    "The right stick turns and tilts the chase camera, which fades back behind you as "
    "you skate. Steering holds the view a push began in, each move can frame the "
    "camera its own way, and first person moves to a button.",
    NULL, "3",
    k_set, SET_N, k_ctl, CTL_N
};

static const struct xbox_mod s_mod;
static const struct xbox_mod_api *s_api;

static int s_on;
static struct orbit_cfg s_cfg;
static struct orbit_state s_st;
static struct orbit_hold s_hold;
static uint32_t s_fpv_mask;
static int s_fpv_id = -1, s_recentre_id = -1;
static int s_fpv_req, s_recentre_req;
static struct orbit_once s_fpv_once;
static int s_steer_held;
static float s_steer_ease;
static struct orbit_steer s_steer;
static struct orbit_frame_cfg s_fcfg;
static struct orbit_frame s_frame;
static int s_frame_any;

/* The player the solver last followed, and where, for the ground speed. */
static uint32_t s_last_player;
static float s_last_x, s_last_z;
static int s_have_last;

/* The player the chase camera last followed and the tick it did, for the
 * first-person toggle: rivals and other CPlayers run the same exec but
 * have no chase camera of their own. */
static uint32_t s_chase_player, s_chase_cam;
static uint32_t s_chase_tick, s_tick;

/* The player the framing last read, for its fall, slope and travel. */
static uint32_t s_fr_player;
static float s_fr_last[3], s_fr_vx, s_fr_vz;
static int s_fr_have;
/* The slope reading, and the ground direction it was taken along (atan2(z,
 * x)), which the view's tilt takes its share of. */
static struct orbit_slope_read s_slope;
static float s_fr_sdir;

/* Between the steering update's pre and post: the camera whose yaw it
 * swapped, and the yaw to put back. Only the outermost call swaps (depth):
 * an update that reached another (a rival's) inside it would otherwise
 * clear the record and leave the held yaw on the camera. */
static uint32_t s_steer_cam, s_steer_saved, s_steer_put;
static int s_steer_depth;
/* The player state the held push belongs to: another one (a character
 * switch) starts a new push. */
static uint32_t s_steer_state;

/* Between the pose helper's pre and post (they nest in the solver): the
 * camera and the two out pointers. The pointers are read in the pre: a
 * helper may reuse its argument slots as locals (the grind one stores
 * floats in them, 0xA36xx), so in the post they can hold anything: a mod-on
 * run read one as an eye pointer and faulted. */
static uint32_t s_pose_cam, s_pose_eye, s_pose_tgt;

#define MEM32(va) XBOX_MOD_MEM32(s_api, (va))
#define MEMF(va)  XBOX_MOD_MEMF(s_api, (va))

static int chase(uint32_t cam)
{
    return cam && MEM32(cam + JSRF_CAM_MODE) == JSRF_CAM_MODE_CHASE;
}

static void drop_turn(void)
{
    orbit_reset(&s_st);
    s_hold.on = 0;
    s_have_last = 0;
}

static void drop_frame(void)
{
    orbit_frame_reset(&s_frame);
    s_fr_have = 0;
    s_fr_vx = s_fr_vz = 0.0f;
    memset(&s_slope, 0, sizeof s_slope);
    s_fr_sdir = 0.0f;
}

/* No held push: the next one starts from the camera's yaw. */
static void drop_steer(void)
{
    s_steer.held = 0;
    s_steer_state = 0;
}

/* The solver's pre, every mode: which move the player is in, how fast they
 * fall, the slope under them and their travel, eased into the framing. */
static void frame_tick(uint32_t cam)
{
    static const struct orbit_slope_cfg scfg = { ORBIT_SLOPE_MIN_MOVE, ORBIT_SLOPE_MAX,
                                                 ORBIT_SLOPE_JUMP };
    struct orbit_frame_in in = { { 0 }, 0.0f, 0.0f, ORBIT_DT };
    uint32_t player = MEM32(cam + JSRF_ACT_PARENT), mode = MEM32(cam + JSRF_CAM_MODE);
    float p[3], d[3] = { 0 }, h = 0.0f;
    int act, moved = 0, i;

    if (!s_frame_any || !player) {
        drop_frame();
        return;
    }
    for (i = 0; i < 3; i++)
        p[i] = MEMF(player + JSRF_PLAYER_POS + 4u * (uint32_t)i);
    if (s_fr_have && player == s_fr_player) {
        for (i = 0; i < 3; i++)
            d[i] = p[i] - s_fr_last[i];
        h = sqrtf(d[0] * d[0] + d[2] * d[2]);
        moved = h < ORBIT_TELEPORT && fabsf(d[1]) < ORBIT_TELEPORT;
    }
    s_fr_player = player;
    for (i = 0; i < 3; i++)
        s_fr_last[i] = p[i];
    s_fr_have = 1;
    s_fr_vx = moved ? d[0] / ORBIT_DT : 0.0f;
    s_fr_vz = moved ? d[2] / ORBIT_DT : 0.0f;

    act = (int)MEM32(player + JSRF_PLAYER_ACT);
    in.on[ORBIT_FRAME_GRIND] = mode == JSRF_CAM_MODE_GRIND;
    in.on[ORBIT_FRAME_WALL] = mode == JSRF_CAM_MODE_WALL;
    in.on[ORBIT_FRAME_DESCEND] = act == JSRF_ACT_VERT;
    if (in.on[ORBIT_FRAME_DESCEND] && moved)
        in.fall_speed = orbit_fall_speed(d[1], ORBIT_DT);
    in.on[ORBIT_FRAME_SLOPE] = mode == JSRF_CAM_MODE_CHASE &&
                               (act == JSRF_ACT_STAND || act == JSRF_ACT_SKATE);
    /* On the ground the player's height is the ground's, so its rise over
     * the ground covered is the slope along the travel. */
    if (orbit_slope_step(&scfg, &s_slope, in.on[ORBIT_FRAME_SLOPE], moved, d[1], h, &in.slope))
        s_fr_sdir = atan2f(d[2], d[0]);
    orbit_frame_step(&s_fcfg, &s_frame, &in);
}

/* The solver's pre: the yaw. */
static void on_solve(struct xbox_mod_call *c, void *user)
{
    uint32_t cam = c->ecx, player;
    struct orbit_in in = { 0 };
    float px, pz, dx, dz, ox, oz;
    int jump = 1;

    (void)user;
    s_chase_player = 0;
    s_chase_cam = 0;
    frame_tick(cam);
    if (!chase(cam)) {
        /* Any other camera re-places the eye itself; a turn kept from
         * before would come back later as an unasked-for swing. */
        drop_turn();
        /* The steering update stops swapping outside the chase camera, so
         * this is where a push held into a grind or a wall ride ends: one
         * kept would steer against a view from before it. */
        drop_steer();
        return;
    }
    player = MEM32(cam + JSRF_ACT_PARENT);
    if (!player)
        return;
    s_chase_player = player;
    s_chase_cam = cam;
    s_chase_tick = s_tick;
    px = MEMF(player + JSRF_PLAYER_POS);
    pz = MEMF(player + JSRF_PLAYER_POS + 8);
    if (s_have_last && player == s_last_player) {
        dx = px - s_last_x;
        dz = pz - s_last_z;
        if (dx * dx + dz * dz < ORBIT_TELEPORT * ORBIT_TELEPORT) {
            in.vx = dx / ORBIT_DT;
            in.vz = dz / ORBIT_DT;
            jump = 0;
        }
    }
    /* A respawn, a stage load, another player or a cut: the game re-places
     * the eye, and a held azimuth would drag it back to the old view. */
    if (jump || MEM32(player + JSRF_PLAYER_CUT)) {
        s_hold.on = 0;
        s_st.yaw = 0.0f;
    }
    s_last_player = player;
    s_last_x = px;
    s_last_z = pz;
    s_have_last = 1;

    /* Seen from above the game's x/z plane is left-handed: the eye going
     * +a in atan2(z, x) about the player turns the view left. So right on
     * the stick is a negative turn, and the logic's up is the pad's -y. */
    in.rx = -MEMF(JSRF_PAD + JSRF_PAD_RX);
    in.ry = -MEMF(JSRF_PAD + JSRF_PAD_RY);
    in.dt = ORBIT_DT;
    in.ex = MEMF(cam + JSRF_CAM_EYE_STATE) - px;
    in.ez = MEMF(cam + JSRF_CAM_EYE_STATE + 8) - pz;
    in.recentre_now = s_recentre_req;
    s_recentre_req = 0;
    /* The solver keeps the eye state's direction from the player (the pose
     * fixes only the distance and the height, and the ease is along it), so
     * the string's drag is the player's move since the last call alone; a
     * direction written here holds through this call. */
    if (MEM32(player + JSRF_PLAYER_CUT) == 0 &&
        orbit_tick(&s_cfg, &s_st, &s_hold, &in, px, pz, &ox, &oz)) {
        MEMF(cam + JSRF_CAM_EYE_STATE) = px + ox;
        MEMF(cam + JSRF_CAM_EYE_STATE + 8) = pz + oz;
    }
}

/* The pose helpers' pre and post: the pitch and the framing, on the pose
 * they wrote. */
static void on_pose_pre(struct xbox_mod_call *c, void *user)
{
    (void)user;
    s_pose_cam = c->ecx;
    s_pose_eye = XBOX_MOD_ARG32(s_api, c, 0);
    s_pose_tgt = XBOX_MOD_ARG32(s_api, c, 1);
}

static void on_pose_post(struct xbox_mod_call *c, void *user)
{
    uint32_t eye_va = s_pose_eye, tgt_va = s_pose_tgt;
    float eye[3], tgt[3], pitch, view, travel = 0.0f;
    int i;

    (void)c;
    (void)user;
    pitch = chase(s_pose_cam) ? s_st.pitch : 0.0f;
    if ((pitch == 0.0f && !s_frame_any) || !s_pose_cam || !eye_va || !tgt_va)
        return;
    for (i = 0; i < 3; i++) {
        eye[i] = MEMF(eye_va + 4u * (uint32_t)i);
        tgt[i] = MEMF(tgt_va + 4u * (uint32_t)i);
    }
    if (!s_frame_any) {
        orbit_tilt_eye(eye, tgt, pitch);
    } else {
        view = atan2f(tgt[2] - eye[2], tgt[0] - eye[0]);
        if (s_fr_vx * s_fr_vx + s_fr_vz * s_fr_vz >= ORBIT_MOVE_MIN * ORBIT_MOVE_MIN)
            travel = orbit_wrap(atan2f(s_fr_vz, s_fr_vx) - view);
        orbit_frame_apply(&s_fcfg, &s_frame, eye, tgt, travel, orbit_wrap(s_fr_sdir - view),
                          pitch);
    }
    for (i = 0; i < 3; i++)
        MEMF(eye_va + 4u * (uint32_t)i) = eye[i];
}

/* The steering update's pre: while the left stick stays pushed, the yaw
 * the push began in stands in for the camera's. Only for the player the
 * chase camera follows (rivals run the same update with no camera of
 * their own), and never while the game's own held yaw is on: it keeps the
 * direction across cuts itself, and its release test reads the yaw. */
static void steer_swap(uint32_t state)
{
    uint32_t cam = s_chase_cam, slot, pad, cur, put;
    float yaw, held, ease = 0.0f;
    int pushed;

    if (!s_steer_held || !cam || !s_chase_player || s_tick - s_chase_tick > 2u ||
        MEM32(s_chase_player + JSRF_ACT_PARENT) != state)
        return;
    if (!chase(cam) || MEM32(cam + JSRF_CAM_LATCH)) {
        drop_steer();
        return;
    }
    if (state != s_steer_state) {
        s_steer.held = 0;
        s_steer_state = state;
    }
    slot = MEM32(state + JSRF_STATE_PAD);
    if (slot == 0xFFFFFFFFu || slot > 3u)
        return;
    pad = MEM32(JSRF_PAD_OF_SLOT + slot * 4u);
    if (pad > 3u)
        return;
    pushed = MEMF(JSRF_PADS + pad * JSRF_PAD_STRIDE + JSRF_PAD_LMAG) != 0.0f;
    cur = MEM32(cam + JSRF_CAM_YAW);
    yaw = orbit_yaw16_rad(cur);
    /* Back on the auto camera, the held direction catches up with the
     * view, at the weight the fade has reached (hold mode has no fade: the
     * delay is enough). */
    if (s_st.idle >= s_cfg.delay)
        ease = s_steer_ease * ORBIT_DT *
               (s_cfg.recentre == ORBIT_RECENTRE_HOLD ? 1.0f : s_st.weight);
    held = orbit_steer_step(&s_steer, pushed, yaw, ease);
    if (!pushed || held == yaw)
        return;
    put = orbit_yaw16_put(cur, held);
    if (put == cur)
        return;
    MEM32(cam + JSRF_CAM_YAW) = put;
    s_steer_cam = cam;
    s_steer_saved = cur;
    s_steer_put = put;
}

/* Puts the camera's yaw back. The update does not write it; if anything
 * else did, keep that. */
static void steer_restore(void)
{
    if (s_steer_cam && MEM32(s_steer_cam + JSRF_CAM_YAW) == s_steer_put)
        MEM32(s_steer_cam + JSRF_CAM_YAW) = s_steer_saved;
    s_steer_cam = 0;
}

static void on_steer_pre(struct xbox_mod_call *c, void *user)
{
    (void)user;
    if (s_steer_depth++ == 0)
        steer_swap(c->ecx);
}

static void on_steer_post(struct xbox_mod_call *c, void *user)
{
    (void)c;
    (void)user;
    if (s_steer_depth > 0 && --s_steer_depth == 0)
        steer_restore();
}

/* The player exec's wrapper, before and after the exec: first person on
 * a button. Off, the exec runs stock. */
int orbit_cam_player_pre(uint32_t player, struct orbit_cam_hid *hid)
{
    uint32_t state;

    hid->state = 0;
    if (!s_api || !s_on || !player)
        return 0;
    if (!s_fpv_mask)
        return 1;
    state = MEM32(player + JSRF_ACT_PARENT);
    if (!state)
        return 1;
    hid->state = state;
    hid->x = MEM32(state + JSRF_STATE_STICK_X);
    hid->y = MEM32(state + JSRF_STATE_STICK_Y);
    MEM32(state + JSRF_STATE_STICK_X) = 0;
    MEM32(state + JSRF_STATE_STICK_Y) = 0;
    return 1;
}

void orbit_cam_player_post(uint32_t player, const struct orbit_cam_hid *hid)
{
    int want;

    if (hid->state) {
        MEM32(hid->state + JSRF_STATE_STICK_X) = hid->x;
        MEM32(hid->state + JSRF_STATE_STICK_Y) = hid->y;
    }
    if (!s_api || !s_on)
        return;
    want = s_fpv_req || (s_fpv_mask && (MEM32(JSRF_PAD + JSRF_PAD_PRESSED) & s_fpv_mask));
    if (!want || !MEM32(player + JSRF_PLAYER_STILL))
        return;
    if (MEM32(player + JSRF_PLAYER_FPV)) {
        if (!orbit_once(&s_fpv_once, s_tick))
            return;
        /* Out again while still standing: with the stick hidden the stock
         * entry never clears it. */
        MEM32(player + JSRF_PLAYER_FPV) = 0;
        s_fpv_req = 0;
    } else if (player == s_chase_player && s_tick - s_chase_tick <= 2u &&
               orbit_once(&s_fpv_once, s_tick)) {
        /* The solver followed this player in mode 3 this tick or the last
         * (the exec and the solver run in either order in a tick). The
         * pressed bit lasts the tick, so orbit_once keeps a second exec in
         * the same tick from leaving again. */
        MEM32(player + JSRF_PLAYER_FPV) = 1;
        s_fpv_req = 0;
    }
}

static void on_frame(void *user)
{
    int fpv, rec;

    (void)user;
    s_tick++;
    /* The frame runs from readInput, which only the main loop calls
     * (0x13B1A, 0x13FA5), never inside the steering update: a depth left
     * here is a post that never ran, which would stop the steering and
     * might leave the held yaw on the camera. */
    if (s_steer_depth != 0) {
        s_api->log(&s_mod, "steering update left at depth %d: yaw put back", s_steer_depth);
        steer_restore();
        s_steer_depth = 0;
    }
    /* Read even while off, so a press made then does not fire later. */
    fpv = s_fpv_id >= 0 && s_api->action_pressed(s_fpv_id);
    rec = s_recentre_id >= 0 && s_api->action_pressed(s_recentre_id);
    if (!s_on)
        return;
    /* A request lasts one tick: the hooks of this tick take it or drop it. */
    s_fpv_req = fpv;
    if (rec)
        s_recentre_req = 1;
}

static void on_enable(int on, void *user)
{
    (void)user;
    on = on != 0;
    if (on == s_on)
        return;
    s_on = on;
    drop_turn();
    drop_frame();
    drop_steer();
    /* Toggled between a pre and its post (the post then never runs). */
    steer_restore();
    s_steer_depth = 0;
    s_fpv_req = s_recentre_req = 0;
    s_api->log(&s_mod, "%s", on ? "on" : "off");
}

static void apply(uint32_t idx, double v)
{
    switch (idx) {
    case SET_SPEED_X: s_cfg.speed_x = DEG(v); break;
    case SET_SPEED_Y: s_cfg.speed_y = DEG(v); break;
    case SET_INVERT_X: s_cfg.invert_x = v != 0; break;
    case SET_INVERT_Y: s_cfg.invert_y = v != 0; break;
    case SET_DEAD_ZONE: s_cfg.dead_zone = (float)v; break;
    case SET_PITCH:
        s_cfg.pitch = v != 0;
        if (!s_cfg.pitch)
            s_st.pitch = 0.0f;
        break;
    case SET_RECENTRE: s_cfg.recentre = (int)v; break;
    case SET_DELAY: s_cfg.delay = (float)v; break;
    case SET_FADE: s_cfg.fade = (float)v; break;
    case SET_RECENTRE_SPEED: s_cfg.recentre_speed = DEG(v); break;
    case SET_STEER:
        s_steer_held = v == 0;
        s_steer.held = 0;
        break;
    case SET_STEER_EASE: s_steer_ease = DEG(v); break;
    case SET_GRIND_HEIGHT: s_fcfg.grind_height = (float)v; break;
    case SET_WALL_LOOK: s_fcfg.wall_look = DEG(v); break;
    case SET_DESCEND_PULL: s_fcfg.descend_pull = (float)v; break;
    case SET_DESCEND_TILT: s_fcfg.descend_tilt = DEG(v); break;
    case SET_SLOPE: s_fcfg.slope = (float)v; break;
    case SET_BLEND: s_fcfg.blend = (float)v; break;
    case SET_FPV:
        s_fpv_mask = (unsigned)v < sizeof k_fpv_mask / sizeof k_fpv_mask[0]
                         ? k_fpv_mask[(unsigned)v] : 0x800;
        break;
    default: break;
    }
    /* No framing asked for: the poses stay the game's, and the framing's
     * reads stop. */
    s_frame_any = s_fcfg.grind_height != 0.0f || s_fcfg.wall_look != 0.0f ||
                  s_fcfg.descend_pull != 0.0f || s_fcfg.descend_tilt != 0.0f ||
                  s_fcfg.slope != 0.0f;
}

static void on_setting(uint32_t idx, double value, void *user)
{
    (void)user;
    apply(idx, value);
}

static int init(const struct xbox_mod_api *api)
{
    uint32_t i;

    s_api = api;
    s_cfg.pitch_lo = ORBIT_PITCH_LO;
    s_cfg.pitch_hi = ORBIT_PITCH_HI;
    s_cfg.move_min = ORBIT_MOVE_MIN;
    s_cfg.move_ref = ORBIT_MOVE_REF;
    s_cfg.settle = ORBIT_SETTLE;
    s_cfg.action_speed = ORBIT_ACTION_SPEED;
    s_fcfg.descend_ref = ORBIT_DESCEND_REF;
    for (i = 0; i < SET_N; i++)
        apply(i, api->setting(&k_desc, i));
    drop_turn();
    drop_frame();
    /* Every slot or none. The first-person half needs no slot: its
     * wrapper is always built (recomp_manual.c). */
    if (!api->hook(JSRF_CAM_SOLVE, on_solve, NULL, 0, NULL) ||
        !api->hook(JSRF_CAM_POSE, on_pose_pre, on_pose_post, 0, NULL) ||
        !api->hook(JSRF_CAM_POSE_GRIND, on_pose_pre, on_pose_post, 0, NULL) ||
        !api->hook(JSRF_CAM_POSE_WALL, on_pose_pre, on_pose_post, 0, NULL) ||
        !api->hook(JSRF_STEER, on_steer_pre, on_steer_post, 0, NULL)) {
        api->log(&s_mod, "a hook slot is missing (game.toml [mods] hook_functions): left out");
        return 1;
    }
    if (!api->on_frame(on_frame, NULL)) {
        api->log(&s_mod, "no frame slot: left out");
        return 1;
    }
    s_fpv_id = api->control_action(&k_desc, CTL_FPV);
    s_recentre_id = api->control_action(&k_desc, CTL_RECENTRE);
    api->actions_arm("mods.orbit_cam.enable");
    api->on_enable(on_enable, NULL);
    api->on_setting(&k_desc, on_setting, NULL);
    s_on = api->setting(&k_desc, SET_ENABLE) != 0;
    if (s_on)
        api->log(&s_mod, "on");
    return 0;
}

static const struct xbox_mod s_mod = {
    "orbit_cam", init, NULL, &k_desc, XBOX_MOD_NEED_HOOK, NULL
};

const void *orbit_cam_mod(void)
{
    return &s_mod;
}

#else /* no mod API v4 in this build: no mod */

const void *orbit_cam_mod(void)
{
    return NULL;
}

int orbit_cam_player_pre(uint32_t player, struct orbit_cam_hid *hid)
{
    (void)player;
    hid->state = 0;
    return 0;
}

void orbit_cam_player_post(uint32_t player, const struct orbit_cam_hid *hid)
{
    (void)player;
    (void)hid;
}

#endif
