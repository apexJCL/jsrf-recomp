/*
 * orbit_cam_logic.c - the orbit camera's maths (orbit_cam_logic.h).
 */
#include <math.h>
#include "orbit_cam_logic.h"

#define ORBIT_PI 3.14159265358979f
#define ORBIT_ELEV_MAX (80.0f * ORBIT_PI / 180.0f)
/* A recentre within this of its aim is done. */
#define ORBIT_DONE (1.0f * ORBIT_PI / 180.0f)
/* A swing whose aim is past this keeps the side it took, until the gap is
 * back under the second. */
#define ORBIT_LATCH (170.0f * ORBIT_PI / 180.0f)
#define ORBIT_LATCH_OFF (160.0f * ORBIT_PI / 180.0f)

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

/* v moved toward 0 by at most d. */
static float toward_zero(float v, float d)
{
    return v > d ? v - d : v < -d ? v + d : 0.0f;
}

void orbit_dead_zone(float *x, float *y, float dz)
{
    float m = sqrtf(*x * *x + *y * *y), k;

    if (m <= dz || m <= 0.0f) {
        *x = *y = 0.0f;
        return;
    }
    /* A diagonal can read past 1 on a square gate: cap the reach. */
    k = (clampf(m, 0.0f, 1.0f) - dz) / (1.0f - dz) / m;
    *x *= k;
    *y *= k;
}

float orbit_wrap(float a)
{
    while (a > ORBIT_PI)
        a -= 2.0f * ORBIT_PI;
    while (a < -ORBIT_PI)
        a += 2.0f * ORBIT_PI;
    return a;
}

void orbit_reset(struct orbit_state *st)
{
    st->yaw = 0.0f;
    st->pitch = 0.0f;
    st->idle = 0.0f;
    st->recentring = 0;
    st->recentre_t = 0.0f;
    st->auto_t = 0.0f;
    st->weight = 0.0f;
    st->side = 0;
    st->side_back = 0;
}

/* The gap to a swing's aim, with its side kept near 180 degrees: there the
 * short way round flips with a little noise (the travel is a one-tick
 * move, the stock azimuth a model), and the swing would go back and
 * forth. */
static float latch_side(int *side, float gap)
{
    float a = fabsf(gap);

    if (a < ORBIT_LATCH_OFF) {
        *side = 0;
        return gap;
    }
    if (!*side) {
        if (a > ORBIT_LATCH)
            *side = gap > 0.0f ? 1 : -1;
    } else if ((gap > 0.0f) != (*side > 0)) {
        gap += (float)*side * 2.0f * ORBIT_PI;
    }
    return gap;
}

/* No swing this tick: a side kept from before would force the next one's,
 * which may start from anywhere. */
static void drop_side(struct orbit_state *st)
{
    st->side = 0;
    st->side_back = 0;
}

float orbit_fade_weight(float auto_t, float fade)
{
    float t;

    if (fade <= 0.0f)
        return 1.0f;
    t = clampf(auto_t / fade, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float orbit_step(const struct orbit_cfg *cfg, struct orbit_state *st,
                 const struct orbit_in *in)
{
    float rx = in->rx, ry = in->ry, yaw, rate, speed, want, fr, full, k;
    int moving, follow, done;

    orbit_dead_zone(&rx, &ry, cfg->dead_zone);
    if (!cfg->pitch)
        ry = 0.0f;
    if (rx != 0.0f || ry != 0.0f) {
        float dp;

        /* The stick always wins over a recentre. */
        st->idle = 0.0f;
        st->recentring = 0;
        st->auto_t = 0.0f;
        st->weight = 0.0f;
        drop_side(st);
        yaw = rx * cfg->speed_x * in->dt;
        if (cfg->invert_x)
            yaw = -yaw;
        /* Up looks up, as in most third-person games: the eye goes down. */
        dp = -ry * cfg->speed_y * in->dt;
        if (cfg->invert_y)
            dp = -dp;
        st->pitch = clampf(st->pitch + dp, cfg->pitch_lo, cfg->pitch_hi);
        st->yaw += yaw;
        if (fabsf(st->yaw) > 2.0f * ORBIT_PI)
            st->yaw = orbit_wrap(st->yaw);
        return yaw;
    }

    st->idle += in->dt;
    if (in->recentre_now) {
        st->recentring = 1;
        st->recentre_t = 0.0f;
    }
    if (!st->recentring &&
        (cfg->recentre == ORBIT_RECENTRE_HOLD || st->idle < cfg->delay)) {
        st->auto_t = 0.0f;
        st->weight = 0.0f;
        drop_side(st);
        return 0.0f;
    }

    speed = sqrtf(in->vx * in->vx + in->vz * in->vz);
    moving = speed >= cfg->move_min;
    follow = cfg->recentre == ORBIT_RECENTRE_FOLLOW || st->recentring;
    if (!st->recentring && follow && !moving) {
        /* Follow while standing: hold, as a modern follow camera does. The
         * fade starts again from nothing once the player skates off, so the
         * swing never resumes at a full rate. */
        st->auto_t = 0.0f;
        st->weight = 0.0f;
        drop_side(st);
        return 0.0f;
    }
    /* The hand-back: the auto camera's rate is scaled by a weight that
     * eases from 0 to 1 over the fade, so the view leaves where the stick
     * put it gently instead of at the full rate; the action needs no
     * fade. */
    st->weight = st->recentring ? 1.0f : orbit_fade_weight(st->auto_t, cfg->fade);
    st->auto_t += in->dt;
    full = st->recentring && cfg->action_speed > 0.0f ? cfg->action_speed : cfg->recentre_speed;
    rate = full * in->dt * st->weight;
    /* The auto camera settles: near its aim the step is a share of the gap,
     * so it slows into place instead of stopping dead at the full rate. The
     * action was asked for and runs straight. */
    k = !st->recentring && cfg->settle > 0.0f ? clampf(in->dt / cfg->settle, 0.0f, 1.0f)
                                              : 1.0f;
    if (moving && follow) {
        /* Behind the travel, faster the faster the player skates, so a
         * slow roll does not whip the view round. The action turns at the
         * full rate. */
        fr = st->recentring ? 1.0f : clampf(speed / cfg->move_ref, 0.0f, 1.0f);
        want = latch_side(&st->side, orbit_wrap(atan2f(-in->vz, -in->vx) - atan2f(in->ez, in->ex)));
        yaw = clampf(want * k, -rate * fr, rate * fr);
        /* This swing is not the mod's turn: it follows the travel, as the
         * stock drag would. Counting it in st->yaw would make a later
         * standing recentre undo it and swing the view away from behind.
         * Once behind, nothing of the stick's turn is left to undo. */
        done = fabsf(want) < ORBIT_DONE;
        if (done)
            st->yaw = 0.0f;
    } else {
        /* Standing, or the return mode: undo the turn the mod added, which
         * leaves the camera where the stock string camera put it. */
        /* Its own side: this gap's step has the other sign, and the action
         * can pass from one branch to the other. */
        want = latch_side(&st->side_back, orbit_wrap(st->yaw));
        done = fabsf(want) < ORBIT_DONE;
        yaw = clampf(-want * k, -rate, rate);
        st->yaw = orbit_wrap(st->yaw + yaw);
    }
    st->pitch = toward_zero(st->pitch, rate);
    if (st->recentring) {
        /* The string drag nudges the eye every tick and a curving player
         * keeps the target moving, so an exact finish may never come: an
         * aim within a degree is done (this step closes it at any speed
         * from 60 deg/s), and a full turn's time ends it anyway, so the
         * action never leaves hold mode following for good. */
        st->recentre_t += in->dt;
        if ((done && st->pitch == 0.0f) ||
            st->recentre_t * full >= 2.0f * ORBIT_PI)
            st->recentring = 0;
    }
    return yaw;
}

int orbit_tick(const struct orbit_cfg *cfg, struct orbit_state *st, struct orbit_hold *h,
               const struct orbit_in *in0, float px, float pz, float *ox, float *oz)
{
    struct orbit_in in = *in0;
    float r = sqrtf(in.ex * in.ex + in.ez * in.ez), rp, yaw, az, sx, sz;
    int was = h->on, keep = 1;

    if (r < 1e-3f) {
        /* The eye on the player has no direction to hold. */
        h->on = 0;
        st->yaw = 0.0f;
        return 0;
    }
    if (was) {
        /* The distance: the longer of the one from the player now and the
         * one the solver left, from the player then. The solver eases it by
         * only 0.2 a call, so the player's move is mostly kept: in front the
         * skater rides at the eye, and from now the eye would close in
         * (about 22 units at a boost); behind, the stock string trails by
         * that move (about 48 units at a boost), and from then the hold
         * would pull it in at the take and the string push it back out at
         * the hand-back. At the side the two agree. */
        sx = in.ex + px - h->px;
        sz = in.ez + pz - h->pz;
        rp = sqrtf(sx * sx + sz * sz);
        if (rp > r)
            r = rp;
        /* The string, run on the stock azimuth: the eye stays put and the
         * player's move turns the direction to it. */
        sx = h->px + h->r * cosf(h->stock) - px;
        sz = h->pz + h->r * sinf(h->stock) - pz;
        if (sx * sx + sz * sz > 1e-6f)
            h->stock = atan2f(sz, sx);
        /* Undo the drag: the eye back at the azimuth the mod set. */
        in.ex = r * cosf(h->az);
        in.ez = r * sinf(h->az);
        st->yaw = orbit_wrap(h->az - h->stock);
    } else {
        h->stock = atan2f(in.ez, in.ex);
    }
    yaw = orbit_step(cfg, st, &in);
    /* Given back, the string has the eye: only the stick or the action
     * takes it again. The auto camera's own swing would only add to the
     * drag (the tilt still levels: it is not the string's). */
    if (!was && (yaw == 0.0f || (st->idle > 0.0f && !st->recentring)))
        return 0;
    az = orbit_wrap(atan2f(in.ez, in.ex) + yaw);
    /* idle > 0: a tick the stick turned is never a release, with any
     * delay (0 included). */
    if (!st->recentring && st->idle > 0.0f && st->idle >= cfg->delay) {
        int moving = in.vx * in.vx + in.vz * in.vz >= cfg->move_min * cfg->move_min;

        /* Hold mode has no swing of its own: the string takes over. The
         * others give the eye back once it is where they aim, where the
         * string then holds it too. Follow: behind the travel, where the
         * drag is nothing; never at the stock azimuth on the way, which on
         * a sharp turn swings at the string's full rate. Return: at the
         * stock azimuth, which the swing reaches only once that has slowed
         * to the swing's own rate (the ease-out trails a moving aim by its
         * step over dt / settle). */
        if (cfg->recentre == ORBIT_RECENTRE_HOLD ||
            (cfg->recentre == ORBIT_RECENTRE_FOLLOW && moving &&
             fabsf(orbit_wrap(atan2f(-in.vz, -in.vx) - az)) < ORBIT_DONE) ||
            (cfg->recentre == ORBIT_RECENTRE_RETURN &&
             fabsf(orbit_wrap(az - h->stock)) < ORBIT_DONE))
            keep = 0;
    }
    h->on = keep;
    h->az = az;
    h->r = r;
    h->px = px;
    h->pz = pz;
    if (!keep) {
        h->stock = az;
        st->yaw = 0.0f;
    }
    *ox = r * cosf(az);
    *oz = r * sinf(az);
    return 1;
}

void orbit_tilt_eye(float eye[3], const float target[3], float pitch)
{
    float vx = eye[0] - target[0], vy = eye[1] - target[1], vz = eye[2] - target[2];
    float h = sqrtf(vx * vx + vz * vz), len, elev, nh;

    if (pitch == 0.0f || h < 1e-4f)
        return;
    len = sqrtf(h * h + vy * vy);
    elev = clampf(atan2f(vy, h) + pitch, -ORBIT_ELEV_MAX, ORBIT_ELEV_MAX);
    nh = len * cosf(elev);
    eye[0] = target[0] + vx * (nh / h);
    eye[1] = target[1] + len * sinf(elev);
    eye[2] = target[2] + vz * (nh / h);
}

float orbit_steer_step(struct orbit_steer *s, int pushed, float cam_yaw, float ease)
{
    float d;

    if (!pushed) {
        s->held = 0;
        return cam_yaw;
    }
    if (!s->held) {
        /* A new push takes the view it starts in. */
        s->held = 1;
        s->yaw = cam_yaw;
        return cam_yaw;
    }
    d = orbit_wrap(cam_yaw - s->yaw);
    if (ease > 0.0f)
        s->yaw = orbit_wrap(s->yaw + clampf(d, -ease, ease));
    return s->yaw;
}

float orbit_yaw16_rad(uint32_t v)
{
    return (float)(v & 0xFFFFu) * (2.0f * ORBIT_PI / 65536.0f);
}

uint32_t orbit_yaw16_put(uint32_t cur, float to)
{
    float d = orbit_wrap(to - orbit_yaw16_rad(cur)) * (65536.0f / (2.0f * ORBIT_PI));

    return cur + (uint32_t)(int32_t)lroundf(d);
}

float orbit_fall_speed(float dy, float dt)
{
    return dt > 0.0f && dy < 0.0f ? -dy / dt : 0.0f;
}

int orbit_slope_step(const struct orbit_slope_cfg *cfg, struct orbit_slope_read *s,
                     int grounded, int moved, float dy, float h, float *slope)
{
    int first = !s->ground;
    float a;

    *slope = s->last;
    s->ground = grounded;
    if (!grounded) {
        s->pending = 0;
        return 0;
    }
    /* A landing's first tick still carries the fall in its rise. */
    if (first || !moved || h < cfg->min_move)
        return 0;
    a = clampf(atan2f(dy, h), -cfg->max, cfg->max);
    if (s->have && fabsf(a - s->last) > cfg->max_jump &&
        !(s->pending && fabsf(a - s->pend) <= cfg->max_jump)) {
        /* A kerb or a step reads as a steep slope for one tick; a real
         * change of slope reads the same on the next. */
        s->pending = 1;
        s->pend = a;
        return 0;
    }
    s->pending = 0;
    s->have = 1;
    s->last = a;
    *slope = a;
    return 1;
}

void orbit_frame_reset(struct orbit_frame *f)
{
    int i;

    for (i = 0; i < ORBIT_FRAME_N; i++)
        f->w[i] = 0.0f;
    f->fall = 0.0f;
    f->slope = 0.0f;
}

void orbit_frame_step(const struct orbit_frame_cfg *cfg, struct orbit_frame *f,
                      const struct orbit_frame_in *in)
{
    float k = cfg->blend > 0.0f ? clampf(in->dt / cfg->blend, 0.0f, 1.0f) : 1.0f;
    float fall = cfg->descend_ref > 0.0f
                     ? clampf(in->fall_speed / cfg->descend_ref, 0.0f, 1.0f) : 0.0f;
    int i;

    /* The weights move at a constant speed, one full blend in cfg->blend
     * seconds, so a move's framing comes and goes in a set time; the fall
     * and the slope are noisy readings and ease exponentially instead. */
    for (i = 0; i < ORBIT_FRAME_N; i++) {
        float want = in->on[i] ? 1.0f : 0.0f;

        f->w[i] += clampf(want - f->w[i], -k, k);
    }
    f->fall += (fall - f->fall) * k;
    f->slope += (in->slope - f->slope) * k;
}

void orbit_frame_apply(const struct orbit_frame_cfg *cfg, const struct orbit_frame *f,
                       float eye[3], const float target[3], float travel, float slope_dir,
                       float pitch)
{
    float vx = eye[0] - target[0], vz = eye[2] - target[2], h;
    float wd = f->w[ORBIT_FRAME_DESCEND] * f->fall, a;

    eye[1] += cfg->grind_height * f->w[ORBIT_FRAME_GRIND];
    /* The view looks from the eye to the target, so turning the eye about
     * the target by a turns the view by a. The wall is beside the travel,
     * so turning toward the travel looks along the wall and off it; the
     * turn stops at the travel, so it never swings past it. */
    if (cfg->wall_look >= 0.0f)
        a = clampf(travel, -cfg->wall_look, cfg->wall_look);
    else
        a = travel > 0.0f ? cfg->wall_look : travel < 0.0f ? -cfg->wall_look : 0.0f;
    a *= f->w[ORBIT_FRAME_WALL];
    if (a != 0.0f) {
        float co = cosf(a), si = sinf(a);

        eye[0] = target[0] + vx * co - vz * si;
        eye[2] = target[2] + vx * si + vz * co;
        vx = eye[0] - target[0];
        vz = eye[2] - target[2];
    }
    h = sqrtf(vx * vx + vz * vz);
    if (wd > 0.0f && cfg->descend_pull != 0.0f && h > 1e-4f) {
        /* Back along the ground direction, so the tilt below keeps it. */
        float k = (h + cfg->descend_pull * wd) / h;

        eye[0] = target[0] + vx * k;
        eye[2] = target[2] + vz * k;
    }
    /* Uphill the eye drops to look up the slope, downhill it rises to look
     * down it. */
    pitch += cfg->descend_tilt * wd -
             cfg->slope * f->slope * cosf(slope_dir) * f->w[ORBIT_FRAME_SLOPE];
    orbit_tilt_eye(eye, target, pitch);
}

int orbit_once(struct orbit_once *o, uint32_t tick)
{
    if (o->used && o->tick == tick)
        return 0;
    o->used = 1;
    o->tick = tick;
    return 1;
}
