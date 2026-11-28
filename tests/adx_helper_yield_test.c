/*
 * adx_helper_yield_test.c - fixes/adx_helper_yield.c against stubs: the
 * generated helper body, the host yield, the priority policy and the guest
 * CPU's back edge. The yield path runs only where guest priorities do not
 * exclude (Wine, macOS), so this is where every branch is exercised: the
 * loop counts and yields as stock counts, stops when the flag is set or
 * when priorities start to be honoured, and always ends in the generated
 * body; with the key off or priorities honoured it runs that body alone.
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "gen/recomp_types.h"

RECOMP_TLS uint32_t g_eax, g_ecx, g_edx, g_esp;
RECOMP_TLS uint32_t g_ebx, g_esi, g_edi;
ptrdiff_t g_xbox_mem_offset;
int32_t g_xbox_guest_cpu_preempt;

extern int jsrf_fix_adx_helper_yield;
void jsrf_adx_helper(void);
int jsrf_adx_helper_report(void);

#define GUEST_SIZE 0x260000u
#define STOP       0x0025EFC0u
#define COUNTER    0x0025EFA8u

static int gen_calls, yields, preempts, priority_on;
static uint32_t gen_saw_stop;
/* Yields before the stub sets the flag (-1 never) or turns priorities on
 * (-1 never), as the unlock's thread or a config reload would. */
static int stop_after, prio_after;

void sub_0013B180_gen(void)
{
    gen_calls++;
    gen_saw_stop = MEM32(STOP);
}

int xbox_GuestPriorityOn(void)
{
    return priority_on;
}

static int suspend_points;

int xbox_GuestSuspendPoint(void)
{
    suspend_points++;
    return 0;
}

void jsrf_host_yield(void)
{
    yields++;
    if (yields == stop_after)
        MEM32(STOP) = 1;
    if (yields == prio_after)
        priority_on = 1;
}

void xbox_GuestCpuPreempt(uint32_t va)
{
    (void)va;
    preempts++;
    g_xbox_guest_cpu_preempt = 0;
}

static int fails;
#define CHECK(c, what) do { if (!(c)) { printf("FAIL %s: %s\n", name, what); fails++; } } while (0)

static void run(const char *name, int key, int prio, uint32_t stop0,
                int stop_n, int prio_n, int preempt, int want_yields,
                uint32_t want_count, uint32_t want_stop)
{
    jsrf_fix_adx_helper_yield = key;
    priority_on = prio;
    stop_after = stop_n;
    prio_after = prio_n;
    g_xbox_guest_cpu_preempt = preempt;
    MEM32(STOP) = stop0;
    MEM32(COUNTER) = 100;
    gen_calls = yields = preempts = suspend_points = 0;
    gen_saw_stop = 0xFFFFFFFFu;

    jsrf_adx_helper();

    CHECK(gen_calls == 1, "the generated body must run once, last");
    CHECK(yields == want_yields, "yield count");
    /* Every yield is also the toolkit's suspend point, where the unlock's
     * suspend parks the helper on POSIX. */
    CHECK(suspend_points == want_yields, "a suspend point before each yield");
    CHECK(MEM32(COUNTER) == want_count, "counter");
    CHECK(gen_saw_stop == want_stop, "flag seen by the generated body");
    CHECK(preempts == (preempt && want_yields > 0), "back edge preempt");
}

int main(void)
{
    void *guest = calloc(1, GUEST_SIZE);
    if (!guest) return 2;
    g_xbox_mem_offset = (ptrdiff_t)(uintptr_t)guest;

    /* The [FIX] line waits for the helper's first yield, then prints once
     * (from the main thread in the game). */
    {
        const char *name = "report before any yield";
        CHECK(jsrf_adx_helper_report() == 0, "printed before the helper yielded");
    }

    /* Each pass counts once, then tests the flag, as stock's loop does: a
     * flag set during a yield is found after the next count, by the break
     * inside the loop, so the counter ends where stock's would (stop_n + 1
     * passes). Priorities turning on end the loop at the back edge instead. */
    /*   name                     key prio stop0 stop_n prio_n pre yields count stop */
    run("yields until the flag",   1,  0,   0,    3,     -1,    0,  3,     104,  1);
    {
        const char *name = "report after a yield";
        CHECK(jsrf_adx_helper_report() == 1, "no [FIX] line after the first yield");
        CHECK(jsrf_adx_helper_report() == 0, "[FIX] line printed twice");
    }
    run("back edge preempts",      1,  0,   0,    1,     -1,    1,  1,     102,  1);
    run("flag already set",        1,  0,   1,    -1,    -1,    0,  0,     100,  1);
    run("priorities turn on",      1,  0,   0,    -1,    2,     0,  2,     102,  0);
    run("priorities honoured",     1,  1,   0,    -1,    -1,    0,  0,     100,  0);
    run("key off",                 0,  0,   0,    -1,    -1,    0,  0,     100,  0);
    free(guest);
    printf("%s\n", fails ? "adx_helper_yield: FAIL" : "adx_helper_yield: ok");
    return fails ? 1 : 0;
}
