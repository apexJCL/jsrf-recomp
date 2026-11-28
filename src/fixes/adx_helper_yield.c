/*
 * adx_helper_yield.c - fix.adx_helper_yield: CRI ADX's lock helper hands
 * its host core back while it idles.
 *
 * The ADX lock (sub_0013B0A0) raises its caller to time critical and, at
 * depth 0->1, resumes a helper thread created at HIGHEST (sub_0013B330);
 * the unlock (sub_0013B0E0) suspends it again at 1->0. The helper is
 * sub_0013B180, `while (!flag) counter++`. On the console's one CPU it only
 * runs while the time-critical locker blocks, and then it keeps every
 * thread below HIGHEST off the CPU: that is the lock. Where the title's
 * priorities do not reach the host (Wine, macOS: xbox_GuestPriorityOn), the
 * helper is a plain peer of the guest main thread, and JSRF pins every guest
 * thread to one host core (main.c, RECOMP_GUEST_CPUS=one). On the Deck the
 * scheduler then gives it 430-650 ms of every second it is resumed, and a
 * session where it stays resumed falls from 56 to 51 flips/s with 2166
 * flips over 20 ms.
 *
 * With the key on (the default) and priorities not honoured, the loop runs
 * here and yields the host thread at its back edge, so a runnable main
 * thread on the core goes first; the counter and flag are read and written
 * as stock does. Once the flag is set, or priorities start being honoured,
 * the generated body takes over: its first test sees the flag and runs the
 * thread's exit, or it goes on spinning as stock. Where priorities are
 * honoured (native Windows, pinned, no guest CPU lock) the generated body
 * runs from the start, since there the spin is what keeps lower threads out.
 *
 * The switch is one way: once the generated body runs, the helper does not
 * come back here, even if priorities stop being honoured later (a failed pin
 * at xbox_GuestPriorityReloadConfig). It then spins as stock does.
 *
 * The unlock's suspend does not stop the helper on the POSIX host: the
 * shim's SuspendThread on another thread only counts. The helper then went
 * on yielding on the guest core for the whole session, always runnable,
 * which is the native Linux build's CPU pressure (PSI some 48% on the Deck
 * and on a desktop, against 16% under Proton, where Wine stops it).
 * So the back edge is also the toolkit's suspend point
 * (xbox_GuestSuspendPoint): a suspended helper parks there until the next
 * lock resumes it, as on the console and Windows. Nothing is held there.
 * Only this loop has the point: the generated body has none, so with the
 * key off (RECOMP_FIX_ADX_HELPER_YIELD=0) or with priorities forced on
 * (RECOMP_GUEST_PRIORITY=2, guest_priority = 2) a POSIX build runs the
 * stock spin, never parks, and the CPU pressure comes back. Neither is a
 * default anywhere.
 *
 * Nothing on the resumed path takes a host lock: the unlock may suspend this
 * thread at any point, and a suspend inside xbox_SpinWait's lock deadlocked
 * the boot under Proton (openspec jsrf-spin-waits). That covers the CRT's
 * stream lock too, so the helper only sets a word and the one [FIX] line is
 * printed from the main thread (jsrf_adx_helper_report, called from
 * readInput's wrapper in recomp_manual.c). recomp_manual.c routes
 * sub_0013B180 here; main.c sets the key from fix.adx_helper_yield
 * (RECOMP_FIX_ADX_HELPER_YIELD) and defines jsrf_host_yield;
 * tests/adx_helper_yield_test.c checks the loop against stubs.
 */

#include <stdio.h>
#include <stdint.h>
#include "gen/recomp_types.h"

int jsrf_fix_adx_helper_yield = 1;

extern void sub_0013B180_gen(void);
extern int xbox_GuestPriorityOn(void);   /* kernel.h */
extern void jsrf_host_yield(void);       /* main.c: SwitchToThread */
extern int xbox_GuestSuspendPoint(void); /* kernel.h */

/* The helper's words. sub_0013B330 clears the flag before it creates the
 * helper; nothing else reads the counter. */
#define ADX_HELPER_STOP    0x0025EFC0u
#define ADX_HELPER_COUNTER 0x0025EFA8u

static int adx_yield_wanted(void)
{
    return jsrf_fix_adx_helper_yield && !xbox_GuestPriorityOn();
}

/* Set by the helper the first time it takes the yield path: a plain store,
 * no lock (see above). */
static volatile int adx_yielded;

/* From the main thread once per frame: prints the [FIX] line once, after
 * the helper first yielded. Returns 1 when it printed. It also asks the
 * priority policy each frame: after xbox_GuestPriorityReloadConfig the first
 * caller recomputes it through recomp_env (getenv, the CRT's environment
 * lock), and this keeps that caller the main thread, not the helper. */
int jsrf_adx_helper_report(void)
{
    static int said;

    (void)xbox_GuestPriorityOn();
    if (said || !adx_yielded)
        return 0;
    said = 1;
    fprintf(stderr, "[FIX] adx_helper_yield: guest priorities do not exclude "
                    "here, the ADX lock helper yields its host thread while "
                    "it idles\n");
    fflush(stderr);
    return 1;
}

/* The loop is stock's after its first test (count, then leave once the flag
 * is set), with a yield on the back edge; the generated body's own first
 * test then sees the flag and runs the exit. */
void jsrf_adx_helper(void)
{
    if (adx_yield_wanted() && MEM32(ADX_HELPER_STOP) == 0) {
        adx_yielded = 1;
        do {
            MEM32(ADX_HELPER_COUNTER) = MEM32(ADX_HELPER_COUNTER) + 1;
            if (MEM32(ADX_HELPER_STOP) != 0)
                break;
            RECOMP_BACK_EDGE(0x0013B1A2u);
            xbox_GuestSuspendPoint();
            jsrf_host_yield();
        } while (adx_yield_wanted());
    }
    RECOMP_ABI_CALL(0x0013B180u, sub_0013B180_gen);
}
