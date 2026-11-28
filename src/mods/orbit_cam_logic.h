/*
 * orbit_cam_logic.h - the orbit camera's maths, with no guest memory and no
 * toolkit: the stick to a turn and a tilt, the recentre, and the tilt of the
 * game's desired eye. orbit_cam.c feeds it from the game; the unit test
 * (tests/orbit_cam_test.c) feeds it by hand.
 *
 * Angles are radians, times seconds, speeds radians per second. The ground
 * plane is the game's x/z, y is up. A yaw turns a point about the player by
 * +a in atan2(z, x).
 */
#ifndef JSRF_ORBIT_CAM_LOGIC_H
#define JSRF_ORBIT_CAM_LOGIC_H

#include <stdint.h>

enum orbit_recentre {
    ORBIT_RECENTRE_FOLLOW = 0, /* hold, then swing behind the travel */
    ORBIT_RECENTRE_HOLD,       /* hold: the stock string drag only */
    ORBIT_RECENTRE_RETURN      /* undo the stick's turn after the delay */
};

struct orbit_cfg {
    float speed_x, speed_y;     /* rad/s at a full push */
    int invert_x, invert_y;
    float dead_zone;            /* radial, 0..1 of the stick's reach */
    int pitch;                  /* the vertical axis tilts the camera */
    float pitch_lo, pitch_hi;   /* the tilt's range, rad; lo < 0 < hi */
    int recentre;               /* enum orbit_recentre */
    float delay;                /* s with the stick idle before a recentre */
    float fade;                 /* s over which the auto camera takes over
                                 * after the delay; 0 at once */
    float recentre_speed;       /* rad/s, the auto camera's full rate */
    float settle;               /* s, the auto camera's ease-out: within
                                 * recentre_speed * settle of its aim it
                                 * closes the gap exponentially at this time
                                 * constant instead of at the full rate, so
                                 * it lands without a stop; 0 none */
    float action_speed;         /* rad/s, the recentre action's rate; 0 the
                                 * recentre speed */
    float move_min;             /* units/s: below it the player stands */
    float move_ref;             /* units/s at which follow turns at full rate */
};

struct orbit_state {
    float yaw;                  /* the turn the mod added, rad */
    float pitch;                /* the tilt, rad; > 0 raises the eye */
    float idle;                 /* s since the stick last moved */
    int recentring;             /* the action asked for one */
    float recentre_t;           /* s since the action fired */
    float auto_t;               /* s the auto camera has been acting */
    float weight;               /* its weight this step, 0..1 */
    int side;                   /* the follow swing's side, kept near 180
                                 * degrees: 1, -1, 0 none */
    int side_back;              /* the same for the swing that undoes the turn */
};

struct orbit_in {
    float rx, ry;               /* the right stick, -1..1: rx > 0 turns the
                                 * eye by +a, ry > 0 is up (looks up) */
    float dt;                   /* s since the last step */
    float vx, vz;               /* the player's ground velocity, units/s */
    float ex, ez;               /* the eye minus the player, ground plane */
    int recentre_now;           /* the recentre action fired */
};

/* Radial dead zone with the rest of the throw rescaled to 0..1, so a push
 * just past the zone starts from zero and a full push stays full. */
void orbit_dead_zone(float *x, float *y, float dz);

/* The angle a - b wrapped to -pi..pi. */
float orbit_wrap(float a);

/* One step: updates st and returns the yaw to turn the eye by now. */
float orbit_step(const struct orbit_cfg *cfg, struct orbit_state *st,
                 const struct orbit_in *in);

/* The auto camera's weight auto_t into a fade of fade s: a smoothstep from
 * 0 to 1, so the hand-back starts and ends without a jolt; 1 with no fade. */
float orbit_fade_weight(float auto_t, float fade);

/* Back to the stock camera: no turn, no tilt. */
void orbit_reset(struct orbit_state *st);

/* The hold on the eye's azimuth about the player (v3). The stock string
 * camera drags the eye behind the player every tick, by the player's own
 * move; while held, each tick puts back the azimuth the mod set the tick
 * before, so only the stick and the mod's own swing move it. The stock
 * azimuth is kept alongside, by running the string on it, so the turn
 * (orbit_state.yaw) is the offset from where the stock camera would be. */
struct orbit_hold {
    int on;                     /* the mod owns the azimuth */
    float az;                   /* the azimuth it set, atan2(z, x) of the
                                 * eye minus the player */
    float stock;                /* where the string would have the eye */
    float r;                    /* the eye's ground distance then */
    float px, pz;               /* the player then */
};

/* One solver tick with the hold. in->ex/ez is the eye state minus the
 * player (px, pz) now, after the drag. Returns 1 when the eye state must be
 * written, at the player plus (*ox, *oz): the ground distance is the
 * game's, only the direction is the mod's. A stick turn or the recentre
 * action takes the hold; it is kept through the delay and the hand-back,
 * and given back to the string once the eye is where the auto camera aims
 * (behind the travel in follow, the stock camera in return), or at the
 * delay in hold mode. The distance is the longer of the one from the player
 * now and the one the solver left, from the player's last position: a held
 * eye keeps its distance as the player skates at it, and keeps the string's
 * trail as the player skates away. */
int orbit_tick(const struct orbit_cfg *cfg, struct orbit_state *st, struct orbit_hold *h,
               const struct orbit_in *in, float px, float pz, float *ox, float *oz);

/* Tilts eye about target by pitch in the vertical plane through both,
 * keeping their distance and the eye's ground direction. The elevation
 * stays inside +-80 degrees so the view never flips over the top. */
void orbit_tilt_eye(float eye[3], const float target[3], float pitch);

/* Steering against the camera yaw from when the push began (the held
 * direction). The angles are radians. */
struct orbit_steer {
    int held;                   /* a push is on and yaw is its frame */
    float yaw;                  /* the yaw it steers against */
};

/* One step: pushed is the left stick past its dead zone, cam_yaw the
 * camera's yaw now, ease the most the held yaw may move toward it this
 * step (0 keeps it). Returns the yaw to steer against; released, cam_yaw. */
float orbit_steer_step(struct orbit_steer *s, int pushed, float cam_yaw, float ease);

/* The game's 16-bit angles (0x10000 a full turn) in the low half of a
 * 32-bit field: to radians, 0..2pi. */
float orbit_yaw16_rad(uint32_t v);

/* The value to write so the angle cur reads to: cur moved the short way
 * round, so its upper bits stay as the game left them (it wraps every
 * difference it takes to 16 bits). */
uint32_t orbit_yaw16_put(uint32_t cur, float to);

/* The fall speed, units/s downward, from the rise dy over dt s; 0 rising. */
float orbit_fall_speed(float dy, float dt);

/* The slope reading along the ground travel, filtered for the one-tick
 * spikes of a landing or a kerb. */
struct orbit_slope_read {
    int ground;                 /* the last tick was on the ground */
    int have;                   /* last holds a reading */
    float last;                 /* the last accepted slope, rad */
    int pending;                /* a jump waits for a second tick */
    float pend;                 /* that jump's reading, rad */
};

struct orbit_slope_cfg {
    float min_move;             /* units of ground covered for a reading */
    float max;                  /* rad, the cap on a reading */
    float max_jump;             /* rad a reading may move in one tick */
};

/* One tick: grounded on the ground, dy and h the rise and the ground
 * covered since the last tick (moved 0: no usable move). Puts the slope to
 * use, rad, > 0 uphill, in *slope, and returns 1 when it is a new reading.
 * The first ground tick after the air reads nothing, and a reading that
 * jumps past max_jump is taken only when the next tick agrees with it. */
int orbit_slope_step(const struct orbit_slope_cfg *cfg, struct orbit_slope_read *s,
                     int grounded, int moved, float dy, float h, float *slope);

/* Per-move framing: offsets on the game's desired eye, each with its own
 * weight that blends in and out at the transition speed. */
struct orbit_frame_cfg {
    float grind_height;         /* units the eye rises while grinding */
    float wall_look;            /* rad the view turns on a wall ride; > 0
                                 * toward the travel, off the wall */
    float descend_pull;         /* units the eye pulls back, falling on vert */
    float descend_tilt;         /* rad the eye rises (looks down), likewise */
    float descend_ref;          /* units/s of fall at which both are full */
    float slope;                /* 0..1 of the slope's angle the view tilts */
    float blend;                /* s a move's framing takes to blend in */
};

enum { ORBIT_FRAME_GRIND, ORBIT_FRAME_WALL, ORBIT_FRAME_DESCEND, ORBIT_FRAME_SLOPE,
       ORBIT_FRAME_N };

struct orbit_frame {
    float w[ORBIT_FRAME_N];     /* each move's weight, 0..1 */
    float fall;                 /* the eased fall amount, 0..1 */
    float slope;                /* the eased slope along the travel, rad */
};

struct orbit_frame_in {
    int on[ORBIT_FRAME_N];      /* the move is on this tick */
    float fall_speed;           /* units/s downward, vert air only */
    float slope;                /* rad, > 0 uphill along the travel */
    float dt;
};

void orbit_frame_reset(struct orbit_frame *f);

/* Eases each weight toward its move's on or off, and the fall and slope
 * toward this tick's, over cfg->blend (at once with no blend). */
void orbit_frame_step(const struct orbit_frame_cfg *cfg, struct orbit_frame *f,
                      const struct orbit_frame_in *in);

/* The framing on the desired eye about the desired target: the grind's
 * height, the wall ride's turn, the descend's pull-back, and the descend's
 * and the slope's tilt added to pitch (the stick's own tilt), all in one
 * tilt so the +-80 degree cap holds. travel is the player's ground travel
 * direction minus the view's (target minus eye), wrapped, rad; 0 when the
 * player is not moving. A positive wall_look turns the view toward the
 * travel, along and off the wall, by at most the gap; a negative one turns
 * it the other way, onto the wall. slope_dir is the direction the slope
 * was measured along minus the view's: the slope tilts the view by its
 * component along the view, so a hill across the view does not tilt it. */
void orbit_frame_apply(const struct orbit_frame_cfg *cfg, const struct orbit_frame *f,
                       float eye[3], const float target[3], float travel, float slope_dir,
                       float pitch);

/* At most one of something per tick. The first-person toggle uses it: the
 * pressed bit lasts the whole tick, so a second CPlayer exec in one tick
 * (catch-up acts) would otherwise enter first person and leave it again. */
struct orbit_once {
    uint32_t tick;
    int used;
};

/* 1 the first time in tick, then 0 until the tick changes. */
int orbit_once(struct orbit_once *o, uint32_t tick);

#endif /* JSRF_ORBIT_CAM_LOGIC_H */
