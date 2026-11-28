/*
 * orbit_cam_test.c - mods/orbit_cam_logic.c by hand: the dead zone, the
 * stick's turn and tilt with their inverts and limits, each recentre mode,
 * the recentre action and its end, a follow swing before a recentre, the
 * eye's tilt about the target, the once-a-tick latch, and v2's fade back to
 * the auto camera, held steering and per-move framing, and v3's hold on the
 * eye's azimuth against a simulated string drag and its hand-back.
 */

#include <math.h>
#include <stdio.h>
#include "orbit_cam_logic.h"

#define PI 3.14159265358979f
#define DEG(d) ((float)(d) * PI / 180.0f)
#define DT (1.0f / 60.0f)

static int failures;

#define CHECK(cond)                                                      \
    do {                                                                 \
        if (!(cond)) {                                                   \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond);   \
            failures++;                                                  \
        }                                                                \
    } while (0)

static int near(float a, float b, float eps)
{
    return fabsf(a - b) <= eps;
}

static struct orbit_cfg cfg_default(void)
{
    struct orbit_cfg c = { 0 };

    c.speed_x = DEG(180);
    c.speed_y = DEG(90);
    c.dead_zone = 0.15f;
    c.pitch = 1;
    c.pitch_lo = DEG(-25);
    c.pitch_hi = DEG(45);
    c.recentre = ORBIT_RECENTRE_FOLLOW;
    c.delay = 1.0f;
    c.recentre_speed = DEG(120);
    c.move_min = 6.0f;
    c.move_ref = 60.0f;
    return c;
}

/* n ticks with the given stick and travel; the eye sits behind +x of the
 * player at (ex, ez) and is turned by each step, as the solver would. */
static float run(const struct orbit_cfg *c, struct orbit_state *st, float rx, float ry,
                 float vx, float vz, float *ex, float *ez, int n)
{
    float total = 0.0f;

    for (int i = 0; i < n; i++) {
        struct orbit_in in = { rx, ry, DT, vx, vz, *ex, *ez, 0 };
        float a = orbit_step(c, st, &in), co = cosf(a), si = sinf(a);
        float x = *ex * co - *ez * si, z = *ex * si + *ez * co;

        *ex = x;
        *ez = z;
        total += a;
    }
    return total;
}

static void test_dead_zone(void)
{
    float x = 0.1f, y = 0.1f;

    orbit_dead_zone(&x, &y, 0.15f);       /* |v| 0.14: inside */
    CHECK(x == 0.0f && y == 0.0f);
    x = 1.0f, y = 0.0f;
    orbit_dead_zone(&x, &y, 0.15f);       /* a full push stays full */
    CHECK(near(x, 1.0f, 1e-5f) && y == 0.0f);
    x = 0.575f, y = 0.0f;
    orbit_dead_zone(&x, &y, 0.15f);       /* halfway through the rest */
    CHECK(near(x, 0.5f, 1e-4f));
    x = 1.0f, y = 1.0f;
    orbit_dead_zone(&x, &y, 0.15f);       /* a square gate's corner caps at 1 */
    CHECK(near(sqrtf(x * x + y * y), 1.0f, 1e-4f));
    x = -0.3f, y = 0.4f;
    orbit_dead_zone(&x, &y, 0.0f);        /* no zone: unchanged */
    CHECK(near(x, -0.3f, 1e-6f) && near(y, 0.4f, 1e-6f));
}

static void test_turn_and_tilt(void)
{
    struct orbit_cfg c = cfg_default();
    struct orbit_state st;
    float ex = 35.0f, ez = 0.0f, a;

    orbit_reset(&st);
    /* One second at a full push right turns 180 degrees. */
    a = run(&c, &st, 1.0f, 0.0f, 0, 0, &ex, &ez, 60);
    CHECK(near(a, DEG(180), 1e-3f));
    CHECK(near(st.yaw, DEG(180), 1e-3f));
    CHECK(near(ex, -35.0f, 1e-2f));
    c.invert_x = 1;
    orbit_reset(&st);
    a = run(&c, &st, 1.0f, 0.0f, 0, 0, &ex, &ez, 30);
    CHECK(near(a, DEG(-90), 1e-3f));

    /* Up looks up: the eye goes down, until the lower limit. */
    c = cfg_default();
    orbit_reset(&st);
    run(&c, &st, 0.0f, 1.0f, 0, 0, &ex, &ez, 10);
    CHECK(near(st.pitch, DEG(-15), 1e-3f));
    run(&c, &st, 0.0f, 1.0f, 0, 0, &ex, &ez, 60);
    CHECK(near(st.pitch, DEG(-25), 1e-5f));
    run(&c, &st, 0.0f, -1.0f, 0, 0, &ex, &ez, 120);
    CHECK(near(st.pitch, DEG(45), 1e-5f));
    c.invert_y = 1;
    orbit_reset(&st);
    run(&c, &st, 0.0f, 1.0f, 0, 0, &ex, &ez, 10);
    CHECK(near(st.pitch, DEG(15), 1e-3f));

    /* Tilt off: the vertical axis does nothing. */
    c = cfg_default();
    c.pitch = 0;
    orbit_reset(&st);
    a = run(&c, &st, 0.0f, 1.0f, 0, 0, &ex, &ez, 30);
    CHECK(a == 0.0f && st.pitch == 0.0f);

    /* Inside the dead zone nothing moves and the idle clock runs. */
    c = cfg_default();
    orbit_reset(&st);
    a = run(&c, &st, 0.1f, 0.05f, 0, 0, &ex, &ez, 30);
    CHECK(a == 0.0f && near(st.idle, 0.5f, 1e-4f));
}

static void test_follow(void)
{
    struct orbit_cfg c = cfg_default();
    struct orbit_state st;
    float ex, ez, a;

    /* Turned 90 degrees, standing: held for good. */
    orbit_reset(&st);
    ex = 35.0f, ez = 0.0f;
    run(&c, &st, 1.0f, -1.0f, 0, 0, &ex, &ez, 30);
    a = run(&c, &st, 0, 0, 0, 0, &ex, &ez, 600);
    CHECK(a == 0.0f && st.pitch > 0.0f);

    /* Skating toward -x at full speed with the eye at +z: inside the delay
     * nothing, then it swings at 120 deg/s until behind (+x), and levels. */
    orbit_reset(&st);
    ex = 0.0f, ez = 35.0f;
    st.pitch = DEG(20);
    a = run(&c, &st, 0, 0, -60.0f, 0, &ex, &ez, 59);
    CHECK(a == 0.0f);
    /* The 60th tick lands on the delay itself, so allow it either way. */
    a = run(&c, &st, 0, 0, -60.0f, 0, &ex, &ez, 31);
    CHECK(near(a, DEG(-60), DEG(2.01)));
    run(&c, &st, 0, 0, -60.0f, 0, &ex, &ez, 60);
    CHECK(near(ex, 35.0f, 1e-2f) && near(ez, 0.0f, 1e-2f));
    CHECK(st.pitch == 0.0f);

    /* At half the reference speed it turns at half the rate. */
    orbit_reset(&st);
    ex = 0.0f, ez = 35.0f;
    st.idle = 2.0f;
    a = run(&c, &st, 0, 0, -30.0f, 0, &ex, &ez, 30);
    CHECK(near(a, DEG(-30), 1e-3f));

    /* Below move_min it is standing still. */
    orbit_reset(&st);
    ex = 0.0f, ez = 35.0f;
    st.idle = 2.0f;
    a = run(&c, &st, 0, 0, -5.0f, 0, &ex, &ez, 30);
    CHECK(a == 0.0f);

    /* The stick cancels a recentre at once. */
    orbit_reset(&st);
    ex = 0.0f, ez = 35.0f;
    st.idle = 2.0f;
    run(&c, &st, 0, 0, -60.0f, 0, &ex, &ez, 5);
    a = run(&c, &st, 0.5f, 0, -60.0f, 0, &ex, &ez, 1);
    CHECK(a > 0.0f && st.idle == 0.0f);
}

static void test_hold_and_return(void)
{
    struct orbit_cfg c = cfg_default();
    struct orbit_state st;
    float ex, ez, a;

    c.recentre = ORBIT_RECENTRE_HOLD;
    orbit_reset(&st);
    ex = 35.0f, ez = 0.0f;
    run(&c, &st, 1.0f, 0, 0, 0, &ex, &ez, 30);
    a = run(&c, &st, 0, 0, -60.0f, 0, &ex, &ez, 600);
    CHECK(a == 0.0f && near(st.yaw, DEG(90), 1e-3f));

    /* Return undoes the stick's own turn after the delay, moving or not. */
    c.recentre = ORBIT_RECENTRE_RETURN;
    orbit_reset(&st);
    ex = 35.0f, ez = 0.0f;
    run(&c, &st, 1.0f, 0, 0, 0, &ex, &ez, 30);
    run(&c, &st, 0, -1.0f, 0, 0, &ex, &ez, 30);
    a = run(&c, &st, 0, 0, 0, 0, &ex, &ez, 59);
    CHECK(a == 0.0f);
    a = run(&c, &st, 0, 0, 0, 0, &ex, &ez, 120);
    CHECK(near(a, DEG(-90), 1e-3f) && near(st.yaw, 0.0f, 1e-4f) && st.pitch == 0.0f);
    CHECK(near(ex, 35.0f, 1e-2f) && near(ez, 0.0f, 1e-2f));

    /* Turned 300 degrees, it returns the short way: 60 back the other way. */
    orbit_reset(&st);
    ex = 35.0f, ez = 0.0f;
    run(&c, &st, 1.0f, 0, 0, 0, &ex, &ez, 100);
    run(&c, &st, 0, 0, 0, 0, &ex, &ez, 60);
    a = run(&c, &st, 0, 0, 0, 0, &ex, &ez, 120);
    CHECK(near(a, DEG(60), 1e-2f) && near(orbit_wrap(st.yaw), 0.0f, 1e-3f));
    CHECK(near(ex, 35.0f, 1e-2f) && near(ez, 0.0f, 1e-2f));
}

static void test_action(void)
{
    struct orbit_cfg c = cfg_default();
    struct orbit_state st;
    struct orbit_in in = { 0 };
    float ex, ez, a;

    /* In hold mode, inside the delay: the action still swings behind the
     * travel, at the full rate whatever the speed. */
    c.recentre = ORBIT_RECENTRE_HOLD;
    orbit_reset(&st);
    st.pitch = DEG(10);
    ex = 0.0f, ez = 35.0f;
    in = (struct orbit_in){ 0, 0, DT, -10.0f, 0, ex, ez, 1 };
    a = orbit_step(&c, &st, &in);
    CHECK(near(a, -DEG(2), 1e-4f) && st.recentring);
    a = run(&c, &st, 0, 0, -10.0f, 0, &ex, &ez, 120);
    CHECK(near(ex, 35.0f, 0.05f) && st.pitch == 0.0f && !st.recentring);

    /* Standing, it undoes the mod's turn instead. */
    orbit_reset(&st);
    ex = 35.0f, ez = 0.0f;
    run(&c, &st, 1.0f, 0, 0, 0, &ex, &ez, 15);
    in = (struct orbit_in){ 0, 0, DT, 0, 0, ex, ez, 1 };
    orbit_step(&c, &st, &in);
    run(&c, &st, 0, 0, 0, 0, &ex, &ez, 60);
    CHECK(near(st.yaw, 0.0f, 1e-4f) && !st.recentring);
}

/* n ticks while moving; after each step the eye is turned by drag, as
 * the string drag or a curving player does in the game. With away, the
 * drag always pushes the eye away from behind the travel. */
static void run_drag(const struct orbit_cfg *c, struct orbit_state *st, float vx, float vz,
                     float *ex, float *ez, int n, float drag, int away)
{
    for (int i = 0; i < n; i++) {
        float d = drag, x, z;

        run(c, st, 0, 0, vx, vz, ex, ez, 1);
        if (away)
            d = orbit_wrap(atan2f(-vz, -vx) - atan2f(*ez, *ex)) > 0.0f ? -drag : drag;
        x = *ex * cosf(d) - *ez * sinf(d);
        z = *ex * sinf(d) + *ez * cosf(d);
        *ex = x;
        *ez = z;
    }
}

/* One tick with the recentre action, the eye turned by the step. */
static float press(const struct orbit_cfg *c, struct orbit_state *st, float vx, float vz,
                   float *ex, float *ez)
{
    struct orbit_in in = { 0, 0, DT, vx, vz, *ex, *ez, 1 };
    float a = orbit_step(c, st, &in), co = cosf(a), si = sinf(a);
    float x = *ex * co - *ez * si, z = *ex * si + *ez * co;

    *ex = x;
    *ez = z;
    return a;
}

/* Review 1, finding 1: a follow swing is not the mod's turn. Turn the
 * stick, let follow swing the eye behind a travel that has turned, then
 * stop and recentre: the eye stays behind, not swung back by the follow. */
static void test_follow_then_recentre(void)
{
    struct orbit_cfg c = cfg_default();
    struct orbit_state st;
    float ex, ez, a;

    orbit_reset(&st);
    ex = 35.0f, ez = 0.0f;
    run(&c, &st, 1.0f, 0, 0, 0, &ex, &ez, 15);          /* +45: eye at 45 deg */
    /* Skating toward -z: behind is +z (90 deg); follow turns the last 45. */
    run(&c, &st, 0, 0, 0, -60.0f, &ex, &ez, 180);
    CHECK(near(ex, 0.0f, 1e-2f) && near(ez, 35.0f, 1e-2f));
    a = press(&c, &st, 0, 0, &ex, &ez);
    a += run(&c, &st, 0, 0, 0, 0, &ex, &ez, 120);
    CHECK(near(a, 0.0f, DEG(1)));
    CHECK(near(ex, 0.0f, 0.1f) && near(ez, 35.0f, 0.1f));
    CHECK(!st.recentring);

    /* The return mode after an action recentre while moving: the same. */
    c.recentre = ORBIT_RECENTRE_RETURN;
    orbit_reset(&st);
    ex = 35.0f, ez = 0.0f;
    run(&c, &st, 1.0f, 0, 0, 0, &ex, &ez, 15);
    press(&c, &st, 0, -60.0f, &ex, &ez);
    run(&c, &st, 0, 0, 0, -60.0f, &ex, &ez, 60);        /* inside the delay */
    CHECK(near(ex, 0.0f, 1e-2f) && near(ez, 35.0f, 1e-2f));
    a = run(&c, &st, 0, 0, 0, 0, &ex, &ez, 180);        /* standing, past it */
    CHECK(near(a, 0.0f, DEG(1)));
}

/* Review 1, finding 2: the action's recentre ends within a degree under a
 * drag, or after a full turn's time against one it cannot beat; after it,
 * hold mode holds again. */
static void test_recentre_ends(void)
{
    struct orbit_cfg c = cfg_default();
    struct orbit_state st;
    float ex, ez, a;

    c.recentre = ORBIT_RECENTRE_HOLD;
    orbit_reset(&st);
    st.pitch = DEG(10);
    ex = 0.0f, ez = 35.0f;
    press(&c, &st, -10.0f, 0, &ex, &ez);
    run_drag(&c, &st, -10.0f, 0, &ex, &ez, 120, DEG(0.5), 1);
    CHECK(!st.recentring && st.pitch == 0.0f);
    a = run(&c, &st, 0, 0, -10.0f, 0, &ex, &ez, 60);
    CHECK(a == 0.0f);

    /* A drag of 3 deg a tick beats the 2 deg a tick recentre: it gives up
     * after 360 / 120 = 3 s. */
    orbit_reset(&st);
    ex = 0.0f, ez = 35.0f;
    press(&c, &st, -10.0f, 0, &ex, &ez);
    run_drag(&c, &st, -10.0f, 0, &ex, &ez, 170, DEG(3), 1);
    CHECK(st.recentring);
    run_drag(&c, &st, -10.0f, 0, &ex, &ez, 20, DEG(3), 1);
    CHECK(!st.recentring);
}

static void test_tilt_eye(void)
{
    float tgt[3] = { 0, 10, 0 }, eye[3], len0, len1;

    /* Level eye 30 out: +30 degrees puts it up and in, same distance. */
    eye[0] = 30, eye[1] = 10, eye[2] = 0;
    orbit_tilt_eye(eye, tgt, DEG(30));
    CHECK(near(eye[0], 30 * cosf(DEG(30)), 1e-3f));
    CHECK(near(eye[1], 10 + 30 * sinf(DEG(30)), 1e-3f));
    CHECK(near(eye[2], 0, 1e-5f));

    /* The ground direction is kept and the distance too. */
    eye[0] = -20, eye[1] = 20, eye[2] = 20;
    len0 = sqrtf(20 * 20 + 10 * 10 + 20 * 20);
    orbit_tilt_eye(eye, tgt, DEG(-25));
    len1 = sqrtf(eye[0] * eye[0] + (eye[1] - 10) * (eye[1] - 10) + eye[2] * eye[2]);
    CHECK(near(len0, len1, 1e-3f));
    CHECK(near(eye[0], -eye[2], 1e-3f) && eye[2] > 0);

    /* Never over the top. */
    eye[0] = 30, eye[1] = 10, eye[2] = 0;
    orbit_tilt_eye(eye, tgt, DEG(170));
    CHECK(eye[0] > 0 && near(atan2f(eye[1] - 10, eye[0]), DEG(80), 1e-3f));

    /* No tilt: untouched. */
    eye[0] = 1, eye[1] = 2, eye[2] = 3;
    orbit_tilt_eye(eye, tgt, 0);
    CHECK(eye[0] == 1 && eye[1] == 2 && eye[2] == 3);
}

/* Review 1, finding 4: one toggle per tick, however often it is asked. */
static void test_once(void)
{
    struct orbit_once o = { 0 };

    CHECK(orbit_once(&o, 0));             /* tick 0 is a tick like any */
    CHECK(!orbit_once(&o, 0));
    CHECK(orbit_once(&o, 1));
    CHECK(!orbit_once(&o, 1) && !orbit_once(&o, 1));
    CHECK(orbit_once(&o, 7));
    CHECK(orbit_once(&o, 0xFFFFFFFFu));
    CHECK(orbit_once(&o, 0));             /* the counter wraps */
}

static void test_wrap(void)
{
    CHECK(near(orbit_wrap(DEG(270)), DEG(-90), 1e-4f));
    CHECK(near(orbit_wrap(DEG(-200)), DEG(160), 1e-4f));
    CHECK(near(orbit_wrap(DEG(10)), DEG(10), 1e-6f));
}

/* v2: after the delay the hand-back eases in over the fade, not at once. */
static void test_fade(void)
{
    struct orbit_cfg c = cfg_default();
    struct orbit_state st = { 0 };
    float ex = 35.0f, ez = 0.0f, a, b;

    CHECK(orbit_fade_weight(0.0f, 0.0f) == 1.0f);
    CHECK(orbit_fade_weight(0.0f, 0.6f) == 0.0f);
    CHECK(near(orbit_fade_weight(0.3f, 0.6f), 0.5f, 1e-5f));
    CHECK(orbit_fade_weight(1.0f, 0.6f) == 1.0f);

    /* Return mode, a 90 degree turn, then the delay. */
    c.recentre = ORBIT_RECENTRE_RETURN;
    c.fade = 0.6f;
    run(&c, &st, -1.0f, 0, 0, 0, &ex, &ez, 30);
    CHECK(near(st.yaw, DEG(-90), 1e-3f));
    CHECK(run(&c, &st, 0, 0, 0, 0, &ex, &ez, 60) == 0.0f);
    /* The fade's first tick has no weight; over the 0.6 s the smoothstep
     * gives half the full rate's 72 degrees. */
    a = run(&c, &st, 0, 0, 0, 0, &ex, &ez, 1);
    CHECK(a == 0.0f);
    a += run(&c, &st, 0, 0, 0, 0, &ex, &ez, 35);
    CHECK(near(a, DEG(36), DEG(2.5f)));
    CHECK(near(st.weight, 1.0f, 0.01f));
    /* Then the full rate: 2 degrees a tick. */
    b = run(&c, &st, 0, 0, 0, 0, &ex, &ez, 1);
    CHECK(near(b, DEG(2), 1e-4f));
    run(&c, &st, 0, 0, 0, 0, &ex, &ez, 60);
    CHECK(near(st.yaw, 0.0f, 1e-4f));

    /* The stick cuts the fade, and the next hand-back starts from nothing. */
    run(&c, &st, -1.0f, 0, 0, 0, &ex, &ez, 10);
    CHECK(st.weight == 0.0f && st.auto_t == 0.0f);
    run(&c, &st, 0, 0, 0, 0, &ex, &ez, 61);
    CHECK(st.weight == 0.0f);

    /* Follow while standing holds and restarts the fade on skating off. */
    c.recentre = ORBIT_RECENTRE_FOLLOW;
    orbit_reset(&st);
    ex = 0.0f, ez = 35.0f;
    run(&c, &st, 0, 0, 0, 0, &ex, &ez, 120);
    CHECK(st.auto_t == 0.0f);
    a = run(&c, &st, 0, 0, 60.0f, 0, &ex, &ez, 1);
    CHECK(a == 0.0f);
    a = run(&c, &st, 0, 0, 60.0f, 0, &ex, &ez, 18);
    CHECK(fabsf(a) > 0.0f && fabsf(a) < DEG(2) * 18 * 0.75f);

    /* The recentre action needs no fade. */
    orbit_reset(&st);
    ex = 35.0f, ez = 0.0f;
    run(&c, &st, -1.0f, 0, 0, 0, &ex, &ez, 30);
    {
        struct orbit_in in = { 0, 0, DT, 0, 0, ex, ez, 1 };

        CHECK(near(orbit_step(&c, &st, &in), DEG(2), 1e-4f));
    }
}

/* v2: a push steers against the view it began in. */
static void test_steer(void)
{
    struct orbit_steer s = { 0 };

    CHECK(orbit_steer_step(&s, 0, DEG(10), 0) == DEG(10) && !s.held);
    CHECK(orbit_steer_step(&s, 1, DEG(10), 0) == DEG(10) && s.held);
    /* The camera turns: the push still steers against 10. */
    CHECK(orbit_steer_step(&s, 1, DEG(80), 0) == DEG(10));
    CHECK(orbit_steer_step(&s, 1, DEG(-170), 0) == DEG(10));
    /* Released: back to the camera; a new push takes the new view. */
    CHECK(orbit_steer_step(&s, 0, DEG(-170), 0) == DEG(-170) && !s.held);
    CHECK(orbit_steer_step(&s, 1, DEG(-170), 0) == DEG(-170));
    /* The catch-up moves the short way round, across the wrap, and stops
     * on the view. */
    CHECK(near(orbit_steer_step(&s, 1, DEG(170), DEG(5)), DEG(-175), 1e-4f));
    for (int i = 0; i < 10; i++)
        orbit_steer_step(&s, 1, DEG(170), DEG(5));
    CHECK(near(s.yaw, DEG(170), 1e-4f));
}

static struct orbit_frame_cfg frame_cfg(void)
{
    struct orbit_frame_cfg f = { 0 };

    f.descend_ref = 120.0f;
    f.blend = 0.25f;
    return f;
}

/* v2: each move's weight blends in and out over the blend time. */
static void test_frame_blend(void)
{
    struct orbit_frame_cfg c = frame_cfg();
    struct orbit_frame f;
    struct orbit_frame_in in = { { 0 }, 0, 0, DT };
    int i;

    orbit_frame_reset(&f);
    in.on[ORBIT_FRAME_GRIND] = 1;
    for (i = 0; i < 7; i++)
        orbit_frame_step(&c, &f, &in);
    CHECK(f.w[ORBIT_FRAME_GRIND] > 0.4f && f.w[ORBIT_FRAME_GRIND] < 0.5f);
    for (i = 0; i < 9; i++)
        orbit_frame_step(&c, &f, &in);
    CHECK(f.w[ORBIT_FRAME_GRIND] == 1.0f && f.w[ORBIT_FRAME_WALL] == 0.0f);
    /* Grind to wall ride: one out while the other comes in. */
    in.on[ORBIT_FRAME_GRIND] = 0;
    in.on[ORBIT_FRAME_WALL] = 1;
    for (i = 0; i < 6; i++)
        orbit_frame_step(&c, &f, &in);
    CHECK(near(f.w[ORBIT_FRAME_GRIND] + f.w[ORBIT_FRAME_WALL], 1.0f, 1e-4f));
    /* No blend: at once. The fall caps at the reference. */
    c.blend = 0.0f;
    in.on[ORBIT_FRAME_DESCEND] = 1;
    in.fall_speed = 300.0f;
    orbit_frame_step(&c, &f, &in);
    CHECK(f.w[ORBIT_FRAME_GRIND] == 0.0f && f.w[ORBIT_FRAME_DESCEND] == 1.0f);
    CHECK(f.fall == 1.0f);
    in.fall_speed = -50.0f;               /* rising: no descend */
    orbit_frame_step(&c, &f, &in);
    CHECK(f.fall == 0.0f);
}

/* v2: the framing's offsets on the desired eye. */
static void test_frame_apply(void)
{
    struct orbit_frame_cfg c = frame_cfg();
    struct orbit_frame f;
    float tgt[3] = { 0, 10, 0 }, eye[3], a;

    /* Nothing asked for, or no weight: untouched. */
    orbit_frame_reset(&f);
    c.grind_height = 5.0f;
    eye[0] = -30, eye[1] = 15, eye[2] = 0;
    orbit_frame_apply(&c, &f, eye, tgt, DEG(20), 0, 0);
    CHECK(eye[0] == -30 && eye[1] == 15 && eye[2] == 0);

    /* Grind: half in, half the height. */
    f.w[ORBIT_FRAME_GRIND] = 0.5f;
    orbit_frame_apply(&c, &f, eye, tgt, 0, 0, 0);
    CHECK(near(eye[1], 17.5f, 1e-5f) && eye[0] == -30);

    /* Wall ride toward the travel: the view (eye to target, +x here) turns
     * by the setting, never past the travel, keeping the distance. */
    orbit_frame_reset(&f);
    c.grind_height = 0;
    c.wall_look = DEG(30);
    f.w[ORBIT_FRAME_WALL] = 1.0f;
    eye[0] = -30, eye[1] = 10, eye[2] = 0;
    orbit_frame_apply(&c, &f, eye, tgt, DEG(50), 0, 0);
    a = atan2f(tgt[2] - eye[2], tgt[0] - eye[0]);
    CHECK(near(a, DEG(30), 1e-4f));
    CHECK(near(sqrtf(eye[0] * eye[0] + eye[2] * eye[2]), 30, 1e-3f));
    eye[0] = -30, eye[1] = 10, eye[2] = 0;
    orbit_frame_apply(&c, &f, eye, tgt, DEG(-10), 0, 0);
    CHECK(near(atan2f(tgt[2] - eye[2], tgt[0] - eye[0]), DEG(-10), 1e-4f));
    /* Onto the wall: away from the travel by the setting. */
    c.wall_look = DEG(-20);
    eye[0] = -30, eye[1] = 10, eye[2] = 0;
    orbit_frame_apply(&c, &f, eye, tgt, DEG(-10), 0, 0);
    CHECK(near(atan2f(tgt[2] - eye[2], tgt[0] - eye[0]), DEG(20), 1e-4f));
    eye[0] = -30, eye[1] = 10, eye[2] = 0;
    orbit_frame_apply(&c, &f, eye, tgt, 0, 0, 0);  /* not moving: no turn */
    CHECK(eye[0] == -30 && eye[2] == 0);

    /* Descend: a full fall pulls back and looks down. */
    orbit_frame_reset(&f);
    c.wall_look = 0;
    c.descend_pull = 10.0f;
    c.descend_tilt = DEG(20);
    f.w[ORBIT_FRAME_DESCEND] = 1.0f;
    f.fall = 1.0f;
    eye[0] = -30, eye[1] = 10, eye[2] = 0;
    orbit_frame_apply(&c, &f, eye, tgt, 0, 0, 0);
    CHECK(near(sqrtf(eye[0] * eye[0] + (eye[1] - 10) * (eye[1] - 10)), 40, 1e-3f));
    CHECK(near(atan2f(eye[1] - 10, -eye[0]), DEG(20), 1e-4f));
    /* Half the fall: half of each. */
    f.fall = 0.5f;
    eye[0] = -30, eye[1] = 10, eye[2] = 0;
    orbit_frame_apply(&c, &f, eye, tgt, 0, 0, 0);
    CHECK(near(atan2f(eye[1] - 10, -eye[0]), DEG(10), 1e-4f));

    /* Slope: uphill drops the eye (looks up), downhill raises it; the
     * stick's tilt adds to it. */
    orbit_frame_reset(&f);
    c.descend_pull = 0;
    c.descend_tilt = 0;
    c.slope = 0.5f;
    f.w[ORBIT_FRAME_SLOPE] = 1.0f;
    f.slope = DEG(20);
    eye[0] = -30, eye[1] = 10, eye[2] = 0;
    orbit_frame_apply(&c, &f, eye, tgt, 0, 0, DEG(5));
    CHECK(near(atan2f(eye[1] - 10, -eye[0]), DEG(-5), 1e-4f));
    f.slope = DEG(-20);
    eye[0] = -30, eye[1] = 10, eye[2] = 0;
    orbit_frame_apply(&c, &f, eye, tgt, 0, 0, 0);
    CHECK(near(atan2f(eye[1] - 10, -eye[0]), DEG(10), 1e-4f));
    /* Measured along a travel the view does not face: only its share
     * along the view tilts it. Across the view, none; facing back down the
     * hill (the camera ahead of the skater), the other way. */
    f.slope = DEG(20);
    eye[0] = -30, eye[1] = 10, eye[2] = 0;
    orbit_frame_apply(&c, &f, eye, tgt, 0, DEG(90), 0);
    CHECK(near(eye[1], 10, 1e-4f));
    eye[0] = -30, eye[1] = 10, eye[2] = 0;
    orbit_frame_apply(&c, &f, eye, tgt, 0, DEG(180), 0);
    CHECK(near(atan2f(eye[1] - 10, -eye[0]), DEG(10), 1e-4f));
    eye[0] = -30, eye[1] = 10, eye[2] = 0;
    orbit_frame_apply(&c, &f, eye, tgt, 0, DEG(60), 0);
    CHECK(near(atan2f(eye[1] - 10, -eye[0]), DEG(-5), 1e-4f));
}

static void test_yaw16(void)
{
    CHECK(orbit_yaw16_rad(0) == 0.0f);
    CHECK(near(orbit_yaw16_rad(0x4000), PI / 2, 1e-6f));
    CHECK(near(orbit_yaw16_rad(0xFFFF), 2 * PI * 65535.0f / 65536.0f, 1e-5f));
    /* Only the low 16 bits are the angle. */
    CHECK(orbit_yaw16_rad(0x12344000u) == orbit_yaw16_rad(0x4000));
    /* The short way round, across the wrap in either direction, keeping
     * the upper bits as the game's own wrapped arithmetic left them. */
    CHECK(orbit_yaw16_put(0x0010, DEG(-0.5)) == 0x0010u - 0x0010u - 91u);
    CHECK(orbit_yaw16_put(0xFFF0, DEG(1)) == 0xFFF0u + 0x10u + 182u);
    CHECK(orbit_yaw16_put(0x00030010u, orbit_yaw16_rad(0x0010)) == 0x00030010u);
    CHECK(orbit_yaw16_put(0x00030000u, PI / 2) == 0x00034000u);
    CHECK(orbit_yaw16_put(0x00030000u, DEG(-90)) == 0x0002C000u);
    CHECK((orbit_yaw16_put(0x7FFF0100u, DEG(170)) & 0xFFFFu) == 0x78E4u);
    CHECK(orbit_yaw16_put(0x7FFF0100u, DEG(170)) >> 16 == 0x7FFFu);
}

static void test_readings(void)
{
    struct orbit_slope_cfg c = { 0.05f, DEG(45), DEG(15) };
    struct orbit_slope_read s = { 0 };
    float a;

    CHECK(orbit_fall_speed(-2.0f, 0.5f) == 4.0f);
    CHECK(orbit_fall_speed(1.0f, DT) == 0.0f);
    CHECK(orbit_fall_speed(-1.0f, 0) == 0.0f);

    /* The first ground tick reads nothing, then a 10 degree slope. */
    CHECK(!orbit_slope_step(&c, &s, 1, 1, tanf(DEG(10)), 1, &a) && a == 0);
    CHECK(orbit_slope_step(&c, &s, 1, 1, tanf(DEG(10)), 1, &a) && near(a, DEG(10), 1e-5f));
    /* Too small a move, or none: the last reading. */
    CHECK(!orbit_slope_step(&c, &s, 1, 1, 0.01f, 0.01f, &a) && near(a, DEG(10), 1e-5f));
    CHECK(!orbit_slope_step(&c, &s, 1, 0, 5, 1, &a) && near(a, DEG(10), 1e-5f));
    /* A kerb: one tick at 40 degrees is held off, the next is flat-ish. */
    CHECK(!orbit_slope_step(&c, &s, 1, 1, tanf(DEG(40)), 1, &a) && near(a, DEG(10), 1e-5f));
    CHECK(orbit_slope_step(&c, &s, 1, 1, tanf(DEG(12)), 1, &a) && near(a, DEG(12), 1e-5f));
    /* A real change of slope: taken on its second tick. */
    CHECK(!orbit_slope_step(&c, &s, 1, 1, tanf(DEG(35)), 1, &a) && near(a, DEG(12), 1e-5f));
    CHECK(orbit_slope_step(&c, &s, 1, 1, tanf(DEG(36)), 1, &a) && near(a, DEG(36), 1e-4f));
    /* The cap. */
    CHECK(orbit_slope_step(&c, &s, 1, 1, 100, 1, &a) && near(a, DEG(45), 1e-5f));
    /* Air, then a landing: its first tick, carrying the fall, reads nothing. */
    CHECK(!orbit_slope_step(&c, &s, 0, 1, -5, 1, &a));
    CHECK(!orbit_slope_step(&c, &s, 1, 1, -5, 1, &a) && near(a, DEG(45), 1e-5f));
}

/* v3: the mod's defaults (orbit_cam.c), for the hold's tests. */
static struct orbit_cfg cfg_v3(void)
{
    struct orbit_cfg c = cfg_default();

    c.delay = 2.0f;
    c.fade = 1.0f;
    c.recentre_speed = DEG(60);
    c.settle = 0.4f;
    c.action_speed = DEG(180);
    c.move_ref = 90.0f;
    return c;
}

/* The game's chase camera as the solver sees it: the eye state stays where
 * it was in the world while the player moves, and the solver eases it
 * toward the pose's distance along its own direction from the player
 * (sub_000A3360), by 0.2 a call (the factor at 0x1CB0E8). That move is the
 * string's drag: at 95 units/s with the eye 35 out at the side, about 155
 * deg/s. */
struct sim {
    float px, pz;               /* the player */
    float ex, ez;               /* the eye state, world */
};

#define SIM_DIST 35.0f
#define SIM_EASE 0.2f

static float sim_az(const struct sim *w)
{
    return atan2f(w->ez - w->pz, w->ex - w->px);
}

/* One tick: the player moves, the solver's pre runs (with the hold, or v2's
 * plain turn), the pose fixes the distance. Returns the azimuth's change. */
static float sim_tick(const struct orbit_cfg *c, struct orbit_state *st, struct orbit_hold *h,
                      struct sim *w, float rx, float vx, float vz, int hold)
{
    float a0 = sim_az(w), ex, ez, r, ox, oz;

    w->px += vx * DT;
    w->pz += vz * DT;
    ex = w->ex - w->px;
    ez = w->ez - w->pz;
    if (hold) {
        struct orbit_in in = { rx, 0, DT, vx, vz, ex, ez, 0 };

        if (orbit_tick(c, st, h, &in, w->px, w->pz, &ox, &oz))
            ex = ox, ez = oz;
    } else {
        struct orbit_in in = { rx, 0, DT, vx, vz, ex, ez, 0 };
        float a = orbit_step(c, st, &in), x = ex * cosf(a) - ez * sinf(a);

        ez = ex * sinf(a) + ez * cosf(a);
        ex = x;
    }
    r = sqrtf(ex * ex + ez * ez);
    w->ex = w->px + ex * (r + (SIM_DIST - r) * SIM_EASE) / r;
    w->ez = w->pz + ez * (r + (SIM_DIST - r) * SIM_EASE) / r;
    return orbit_wrap(sim_az(w) - a0);
}

static float sim_dist(const struct sim *w)
{
    return sqrtf((w->ex - w->px) * (w->ex - w->px) + (w->ez - w->pz) * (w->ez - w->pz));
}

/* v3, the bug: while skating the string's drag cancelled the stick, so the
 * view stalled near the side. Held, a full push goes all the way round at
 * the stick's own rate, at a plain skate and at a boost. */
static void test_hold_full_turn(void)
{
    struct orbit_cfg c = cfg_v3();
    struct orbit_state st;
    struct orbit_hold h = { 0 };
    struct sim w;
    float turned, speeds[] = { 95.0f, 200.0f };
    int i, k;

    for (k = 0; k < 2; k++) {
        /* v2's plain turn against the drag: never round to the front. */
        orbit_reset(&st);
        w = (struct sim){ 0, 0, -SIM_DIST, 0 };
        for (i = 0, turned = 0; i < 150; i++)
            turned += sim_tick(&c, &st, &h, &w, -1.0f, speeds[k], 0, 0);
        CHECK(fabsf(turned) < DEG(150));

        /* Held: 2.5 s of a full push is 450 degrees, every tick 3. */
        orbit_reset(&st);
        h.on = 0;
        w = (struct sim){ 0, 0, -SIM_DIST, 0 };
        for (i = 0, turned = 0; i < 150; i++) {
            float d = sim_tick(&c, &st, &h, &w, -1.0f, speeds[k], 0, 1);

            CHECK(near(d, DEG(-3), 1e-3f));
            turned += d;
        }
        CHECK(near(turned, DEG(-450), DEG(0.5)) && h.on);
        /* The turn is the offset from where the string would have the eye:
         * after 2.5 s of skating straight that is behind, so the view is
         * 450 = 90 degrees off it. */
        CHECK(near(fabsf(st.yaw), DEG(90), DEG(2)));
    }

    /* Standing still the hold changes nothing: the stick turns as before. */
    orbit_reset(&st);
    h.on = 0;
    w = (struct sim){ 0, 0, -SIM_DIST, 0 };
    for (i = 0, turned = 0; i < 60; i++)
        turned += sim_tick(&c, &st, &h, &w, 1.0f, 0, 0, 1);
    CHECK(near(turned, DEG(180), 1e-2f));

    /* Untouched, the hold never takes the eye: the string drags it. */
    orbit_reset(&st);
    h.on = 0;
    w = (struct sim){ 0, 0, 0, SIM_DIST };
    sim_tick(&c, &st, &h, &w, 0, 95.0f, 0, 1);
    CHECK(!h.on && fabsf(orbit_wrap(sim_az(&w) - DEG(90))) > DEG(1));
}

/* v3, the hand-back: the stick left at the side while skating. The view
 * holds for the delay, then swings behind the travel at no more than the
 * recentre speed, with no jolt (the rate builds and eases out), and the
 * string, given the eye back once it is behind, keeps it there. */
static void test_hold_hand_back(void)
{
    struct orbit_cfg c = cfg_v3();
    struct orbit_state st;
    struct orbit_hold h = { 0 };
    struct sim w;
    float d, last = 0, peak = 0, jolt = 0;
    int i, t_back = -1;

    orbit_reset(&st);
    w = (struct sim){ 0, 0, -SIM_DIST, 0 };
    for (i = 0; i < 30; i++)                        /* 90 degrees: the side */
        sim_tick(&c, &st, &h, &w, 1.0f, 95.0f, 0, 1);
    CHECK(near(sim_az(&w), DEG(-90), DEG(0.5)));
    /* The delay: the view does not move, though the skater does. */
    for (i = 0, d = 0; i < 119; i++)
        d += fabsf(sim_tick(&c, &st, &h, &w, 0, 95.0f, 0, 1));
    CHECK(d < 1e-4f && h.on);
    /* The hand-back. */
    for (i = 0; i < 600 && h.on; i++) {
        d = fabsf(sim_tick(&c, &st, &h, &w, 0, 95.0f, 0, 1));
        CHECK(d <= DEG(60) * DT + 1e-5f);
        if (d - last > jolt)
            jolt = d - last;
        if (d > peak)
            peak = d;
        last = d;
    }
    t_back = i;
    CHECK(!h.on);
    /* The fade's smoothstep builds the rate over 1 s: never more than
     * 1.5 * 60 deg/s^2, about 0.025 degrees a tick each tick. */
    CHECK(jolt <= DEG(60) * 1.5f * DT * DT * 1.05f);
    CHECK(near(peak, DEG(1), 1e-3f));
    /* 90 degrees: the 1 s fade covers 30, the full rate the next ~36, the
     * settle the last ~24 over ~1.3 s; about 3 s in all. */
    CHECK(t_back > 150 && t_back < 230);
    CHECK(fabsf(orbit_wrap(sim_az(&w) - DEG(180))) < DEG(1));
    /* After it, the string alone: within a degree of behind its drag is
     * under 0.05 degrees a tick, about the settle's last step (its time
     * constant, 0.4 s, is the string's own at a plain skate: 35 units out
     * over 95 units/s), and dies away, so the hand-over shows no step. */
    for (i = 0, last = DEG(1); i < 120; i++) {
        d = fabsf(sim_tick(&c, &st, &h, &w, 0, 95.0f, 0, 1));
        CHECK(d < DEG(0.05) && d <= last + 1e-5f);
        last = d;
    }
    CHECK(!h.on);

    /* v2's numbers on the plain turn, from the side: its follow and the
     * drag together peak at 2.7 times v3's rate. */
    {
        struct orbit_cfg v2 = cfg_v3();
        float fast = 0;

        v2.delay = 1.0f, v2.fade = 0.6f, v2.recentre_speed = DEG(120), v2.settle = 0;
        orbit_reset(&st);
        w = (struct sim){ 0, 0, 0, -SIM_DIST };
        st.idle = 2.0f;
        for (i = 0; i < 120; i++) {
            d = fabsf(sim_tick(&v2, &st, &h, &w, 0, 95.0f, 0, 0));
            if (d > fast)
                fast = d;
        }
        CHECK(fast > DEG(60) * DT * 2.5f);  /* 2.7 degrees a tick, 162 deg/s */
    }

    /* Standing, follow holds the view for good, and skating off starts the
     * fade from nothing. */
    orbit_reset(&st);
    h.on = 0;
    w = (struct sim){ 0, 0, -SIM_DIST, 0 };
    for (i = 0; i < 30; i++)
        sim_tick(&c, &st, &h, &w, 1.0f, 0, 0, 1);
    for (i = 0, d = 0; i < 600; i++)
        d += fabsf(sim_tick(&c, &st, &h, &w, 0, 0, 0, 1));
    CHECK(d < 1e-4f && h.on);
    d = fabsf(sim_tick(&c, &st, &h, &w, 0, 95.0f, 0, 1));
    CHECK(d < 1e-4f && h.on);

    /* Hold mode: no swing; at the delay the string has the eye again. */
    c.recentre = ORBIT_RECENTRE_HOLD;
    orbit_reset(&st);
    h.on = 0;
    w = (struct sim){ 0, 0, -SIM_DIST, 0 };
    for (i = 0; i < 30; i++)
        sim_tick(&c, &st, &h, &w, 1.0f, 95.0f, 0, 1);
    for (i = 0; i < 119; i++)
        sim_tick(&c, &st, &h, &w, 0, 95.0f, 0, 1);
    CHECK(h.on);
    sim_tick(&c, &st, &h, &w, 0, 95.0f, 0, 1);
    sim_tick(&c, &st, &h, &w, 0, 95.0f, 0, 1);
    CHECK(!h.on);
    CHECK(fabsf(sim_tick(&c, &st, &h, &w, 0, 95.0f, 0, 1)) > DEG(1));

    /* Return mode, skating: back to where the string would have the eye,
     * which by then is behind the travel. */
    c.recentre = ORBIT_RECENTRE_RETURN;
    orbit_reset(&st);
    h.on = 0;
    w = (struct sim){ 0, 0, -SIM_DIST, 0 };
    for (i = 0; i < 30; i++)
        sim_tick(&c, &st, &h, &w, 1.0f, 95.0f, 0, 1);
    for (i = 0; i < 600 && h.on; i++)
        CHECK(fabsf(sim_tick(&c, &st, &h, &w, 0, 95.0f, 0, 1)) <= DEG(60) * DT + 1e-5f);
    CHECK(!h.on && fabsf(orbit_wrap(sim_az(&w) - DEG(180))) < DEG(1.5));

    /* The recentre action: straight behind at its own 180 deg/s. */
    c.recentre = ORBIT_RECENTRE_FOLLOW;
    orbit_reset(&st);
    h.on = 0;
    w = (struct sim){ 0, 0, -SIM_DIST, 0 };
    for (i = 0; i < 30; i++)
        sim_tick(&c, &st, &h, &w, 1.0f, 95.0f, 0, 1);
    {
        float ox, oz, ex = w.ex - w.px, ez = w.ez - w.pz;
        struct orbit_in in = { 0, 0, DT, 95.0f, 0, ex, ez, 1 };

        CHECK(orbit_tick(&c, &st, &h, &in, w.px, w.pz, &ox, &oz));
        CHECK(near(fabsf(orbit_wrap(atan2f(oz, ox) - atan2f(ez, ex))), DEG(3), 1e-3f));
    }
}

/* Review 1084 finding 1: with no delay a pushed tick is still never a
 * release, in any mode, so the full turn holds. */
static void test_hold_no_delay(void)
{
    struct orbit_cfg c = cfg_v3();
    struct orbit_state st;
    struct orbit_hold h = { 0 };
    struct sim w;
    int m, i;

    c.delay = 0.0f;
    for (m = ORBIT_RECENTRE_FOLLOW; m <= ORBIT_RECENTRE_RETURN; m++) {
        float turned = 0;

        c.recentre = m;
        orbit_reset(&st);
        h.on = 0;
        w = (struct sim){ 0, 0, -SIM_DIST, 0 };
        for (i = 0; i < 150; i++) {
            float d = sim_tick(&c, &st, &h, &w, -1.0f, 95.0f, 0, 1);

            CHECK(near(d, DEG(-3), 1e-3f) && h.on);
            turned += d;
        }
        CHECK(near(turned, DEG(-450), DEG(0.5)));
        /* A light push, under the release's degree a tick, holds too. */
        for (i = 0; i < 60; i++) {
            float d = sim_tick(&c, &st, &h, &w, -0.3f, 95.0f, 0, 1);

            CHECK(d < 0.0f && d > DEG(-1) && h.on);
        }
        /* Let go: hold mode gives the eye back on the first idle tick. */
        sim_tick(&c, &st, &h, &w, 0, 95.0f, 0, 1);
        CHECK(m != ORBIT_RECENTRE_HOLD || !h.on);
    }
}

/* Review 1084 finding 2: an eye held in front, the skater riding at it.
 * The hold keeps the distance the solver left, so the eye stays out at the
 * pose's distance instead of settling where the ease makes up the move
 * (35 - v * dt * 0.8 / 0.2: about 29 units at a skate, 22 at a boost). */
static void test_hold_front_distance(void)
{
    struct orbit_cfg c = cfg_v3();
    struct orbit_state st;
    struct orbit_hold h = { 0 };
    struct sim w;
    float v[] = { 95.0f, 200.0f };
    int k, i;

    for (k = 0; k < 2; k++) {
        orbit_reset(&st);
        h.on = 0;
        w = (struct sim){ 0, 0, -SIM_DIST, 0 };
        for (i = 0; i < 60; i++)                    /* 180 degrees: in front */
            sim_tick(&c, &st, &h, &w, 1.0f, v[k], 0, 1);
        for (i = 0; i < 110; i++) {
            sim_tick(&c, &st, &h, &w, 0, v[k], 0, 1);
            CHECK(h.on && near(sim_dist(&w), SIM_DIST, 0.5f));
        }
        CHECK(fabsf(orbit_wrap(sim_az(&w))) < DEG(1));
    }
}

/* Review 1084 round 2, R2-1: behind the moving skater the stock string
 * trails out past the pose's distance (35 + v * dt * 0.8 / 0.2: about 48
 * units at a boost). A stick touch there takes the hold, and the follow
 * hand-back gives it back on the straight; the distance must not be pulled
 * in at the take nor pushed back out at the hand-back. */
static void test_hold_behind_distance(void)
{
    struct orbit_cfg c = cfg_v3();
    struct orbit_state st;
    struct orbit_hold h = { 0 };
    struct sim w;
    float d0;
    int i, n;

    orbit_reset(&st);
    w = (struct sim){ 0, 0, -SIM_DIST, 0 };
    for (i = 0; i < 120; i++)                       /* the stock trail settles */
        sim_tick(&c, &st, &h, &w, 0, 200.0f, 0, 1);
    d0 = sim_dist(&w);
    CHECK(!h.on && near(d0, SIM_DIST + 200.0f * DT * 4.0f, 0.1f));
    for (i = 0; i < 4; i++) {                       /* a touch: 12 degrees */
        sim_tick(&c, &st, &h, &w, 1.0f, 200.0f, 0, 1);
        CHECK(h.on && near(sim_dist(&w), d0, 0.5f));
    }
    for (i = 0; i < 900 && h.on; i++) {
        sim_tick(&c, &st, &h, &w, 0, 200.0f, 0, 1);
        CHECK(near(sim_dist(&w), d0, 0.5f));
    }
    CHECK(!h.on && fabsf(orbit_wrap(sim_az(&w) - DEG(180))) < DEG(1));
    for (n = 0; n < 120; n++) {
        sim_tick(&c, &st, &h, &w, 0, 200.0f, 0, 1);
        CHECK(near(sim_dist(&w), d0, 0.5f));
    }
}

/* Review 1084 finding 7: the stick takes the hold back mid hand-back. It
 * turns at its own rate with the drag still undone, the swing stops, and a
 * new delay starts before the next hand-back, which ends behind. */
static void test_hold_retake(void)
{
    struct orbit_cfg c = cfg_v3();
    struct orbit_state st;
    struct orbit_hold h = { 0 };
    struct sim w;
    float d;
    int i;

    orbit_reset(&st);
    w = (struct sim){ 0, 0, -SIM_DIST, 0 };
    for (i = 0; i < 30; i++)                        /* the eye at the side */
        sim_tick(&c, &st, &h, &w, 1.0f, 95.0f, 0, 1);
    for (i = 0; i < 180; i++)                       /* the delay, part of the fade */
        sim_tick(&c, &st, &h, &w, 0, 95.0f, 0, 1);
    CHECK(h.on && st.weight > 0.0f);
    for (i = 0; i < 10; i++) {
        d = sim_tick(&c, &st, &h, &w, 1.0f, 95.0f, 0, 1);
        CHECK(near(d, DEG(3), 1e-3f) && h.on && st.weight == 0.0f);
    }
    for (i = 0, d = 0; i < 119; i++)                /* a new delay */
        d += fabsf(sim_tick(&c, &st, &h, &w, 0, 95.0f, 0, 1));
    CHECK(d < 1e-4f && h.on);
    for (i = 0; i < 900 && h.on; i++)
        CHECK(fabsf(sim_tick(&c, &st, &h, &w, 0, 95.0f, 0, 1)) <= DEG(60) * DT + 1e-5f);
    CHECK(!h.on && fabsf(orbit_wrap(sim_az(&w) - DEG(180))) < DEG(1));
}

/* Review 1084 finding 3: a sharp turn mid hand-back. The stock azimuth
 * swings to the new behind at the string's rate and crosses the eye on the
 * way; follow must not give the eye back there, or the view would jump to
 * that rate. It hands back only behind the new travel, where the string
 * drags by nothing. */
static void test_hold_sharp_turn(void)
{
    struct orbit_cfg c = cfg_v3();
    struct orbit_state st;
    struct orbit_hold h = { 0 };
    struct sim w;
    float d, last, vx, vz;
    int i;

    orbit_reset(&st);
    w = (struct sim){ 0, 0, -SIM_DIST, 0 };
    for (i = 0; i < 30; i++)                        /* the eye at the side */
        sim_tick(&c, &st, &h, &w, 1.0f, 95.0f, 0, 1);
    for (i = 0; i < 180; i++)                       /* the delay, part of the fade */
        sim_tick(&c, &st, &h, &w, 0, 95.0f, 0, 1);
    CHECK(h.on);
    /* The skater turns 135 degrees toward the eye's side: behind is now at
     * -45, and the stock azimuth, from 180, sweeps past the eye (near -100)
     * on its way there at the string's rate. */
    vx = 95.0f * cosf(DEG(135)), vz = 95.0f * sinf(DEG(135));
    for (i = 0; i < 900 && h.on; i++)
        CHECK(fabsf(sim_tick(&c, &st, &h, &w, 0, vx, vz, 1)) <= DEG(60) * DT + 1e-5f);
    CHECK(!h.on && fabsf(orbit_wrap(sim_az(&w) - DEG(-45))) < DEG(1));
    for (i = 0, last = DEG(1); i < 120; i++) {
        d = fabsf(sim_tick(&c, &st, &h, &w, 0, vx, vz, 1));
        CHECK(d < DEG(0.05) && d <= last + 1e-5f);
        last = d;
    }
}

/* Review 1084 finding 4: on a steady curve the hold trails the travel by
 * its rate times the settle, and the string, once it has the eye, by its
 * rate times r / v: about the same, so the view keeps one lag whichever has
 * it, with no jolt and inside the recentre speed. (Here the swing crosses
 * behind early and gives the eye back; one that starts on the far side
 * trails and keeps the hold, design.md.) */
static void test_hold_curve(void)
{
    struct orbit_cfg c = cfg_v3();
    struct orbit_state st;
    struct orbit_hold h = { 0 };
    struct sim w;
    float th = 0, om = DEG(30), d, last = 0, lag = 0;
    int i;

    orbit_reset(&st);
    w = (struct sim){ 0, 0, -SIM_DIST, 0 };
    for (i = 0; i < 30; i++)
        sim_tick(&c, &st, &h, &w, 1.0f, 95.0f, 0, 1);
    for (i = 0; i < 600; i++) {
        th += om * DT;
        d = fabsf(sim_tick(&c, &st, &h, &w, 0, 95.0f * cosf(th), 95.0f * sinf(th), 1));
        CHECK(d <= DEG(60) * DT + 1e-5f);
        if (i > 120)
            CHECK(fabsf(d - last) < DEG(0.05));
        last = d;
        lag = orbit_wrap(th + DEG(180) - sim_az(&w));
    }
    CHECK(near(fabsf(lag), om * c.settle, DEG(2)));
}

/* Review 1084 finding 7: up and down alone. Held, the tilt moves and the
 * azimuth holds (the drag still undone, the delay restarted); not held, the
 * hold is not taken and the string drags as stock. */
static void test_hold_pitch_only(void)
{
    struct orbit_cfg c = cfg_v3();
    struct orbit_state st;
    struct orbit_hold h = { 0 };
    struct sim w;
    float a;
    int i;

    orbit_reset(&st);
    w = (struct sim){ 0, 0, -SIM_DIST, 0 };
    for (i = 0; i < 30; i++)
        sim_tick(&c, &st, &h, &w, 1.0f, 95.0f, 0, 1);
    a = sim_az(&w);
    for (i = 0; i < 30; i++) {
        float ex = w.ex - w.px, ez = w.ez - w.pz, ox, oz;
        struct orbit_in in = { 0, 1.0f, DT, 95.0f, 0, 0, 0, 0 };

        w.px += 95.0f * DT;
        in.ex = ex - 95.0f * DT, in.ez = ez;
        CHECK(orbit_tick(&c, &st, &h, &in, w.px, w.pz, &ox, &oz) && h.on);
        w.ex = w.px + ox, w.ez = w.pz + oz;
    }
    CHECK(near(sim_az(&w), a, 1e-4f) && st.pitch < DEG(-20) && st.idle == 0.0f);

    orbit_reset(&st);
    h.on = 0;
    {
        float ox, oz;
        struct orbit_in in = { 0, 1.0f, DT, 95.0f, 0, 0, SIM_DIST, 0 };

        CHECK(!orbit_tick(&c, &st, &h, &in, 0, 0, &ox, &oz) && !h.on);
        CHECK(st.pitch < 0.0f);
    }
}

/* Review 1084 finding 5: an aim near 180 degrees whose side flips with the
 * travel's noise. The swing keeps the side it took. */
static void test_latch_side(void)
{
    struct orbit_cfg c = cfg_v3();
    struct orbit_state st;
    float y, sum = 0;
    int i;

    c.delay = 0.0f;
    c.fade = 0.0f;
    orbit_reset(&st);
    st.idle = 1.0f;
    for (i = 0; i < 20; i++) {
        /* The eye in front, the travel's direction wobbling 2 degrees. */
        float n = (i & 1) ? DEG(2) : DEG(-2);
        struct orbit_in in = { 0, 0, DT, 95.0f * cosf(n), 95.0f * sinf(n), 0, 0, 0 };

        in.ex = SIM_DIST * cosf(sum), in.ez = SIM_DIST * sinf(sum);
        y = orbit_step(&c, &st, &in);
        CHECK(i == 0 || (y > 0.0f) == (sum > 0.0f));
        sum += y;
    }
    CHECK(fabsf(sum) > DEG(10));
    /* Round 2, R2-2: a tick with no swing drops the side, so a swing that
     * starts later picks its own. Standing in follow: */
    {
        struct orbit_in in = { 0, 0, DT, 0, 0, -SIM_DIST, 0, 0 };

        st.side = 1, st.side_back = -1;
        CHECK(orbit_step(&c, &st, &in) == 0.0f && st.side == 0 && st.side_back == 0);
        /* Hold mode, inside its delay: */
        c.recentre = ORBIT_RECENTRE_HOLD;
        c.delay = 2.0f;
        st.idle = 0.0f;
        st.side = 1, st.side_back = 1;
        in.vx = 95.0f;
        CHECK(orbit_step(&c, &st, &in) == 0.0f && st.side == 0 && st.side_back == 0);
    }
}

int main(void)
{
    test_dead_zone();
    test_yaw16();
    test_readings();
    test_turn_and_tilt();
    test_follow();
    test_hold_and_return();
    test_action();
    test_follow_then_recentre();
    test_recentre_ends();
    test_tilt_eye();
    test_once();
    test_wrap();
    test_fade();
    test_steer();
    test_frame_blend();
    test_frame_apply();
    test_hold_full_turn();
    test_hold_hand_back();
    test_hold_no_delay();
    test_hold_front_distance();
    test_hold_behind_distance();
    test_hold_retake();
    test_hold_sharp_turn();
    test_hold_curve();
    test_hold_pitch_only();
    test_latch_side();
    if (failures) {
        fprintf(stderr, "orbit_cam_test: %d failure(s)\n", failures);
        return 1;
    }
    printf("orbit_cam_test: ok\n");
    return 0;
}
