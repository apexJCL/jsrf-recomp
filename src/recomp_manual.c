/**
 * Manual function overrides and ICALL diagnostics
 *
 * This file provides:
 *   - recomp_lookup_manual()  : intercept specific Xbox VAs with hand-written code
 *   - recomp_icall_fail_log() : log when an indirect call target can't be resolved
 *   - ICALL trace ring buffer  : globals used by the RECOMP_ICALL macro
 *
 * The recomp pipeline generates an auto-dispatch table (recomp_lookup) that
 * resolves most function addresses. recomp_lookup_manual() is called FIRST,
 * giving you a chance to override any function with a custom implementation.
 *
 * Common reasons to add manual overrides:
 *   - Trace a function to understand call flow (wrap the generated version)
 *   - Fix a function the lifter translated incorrectly
 *   - Stub out a function that crashes (return early, set eax to a safe value)
 *   - Redirect a function to a native implementation (e.g., skip CRT init)
 *   - Intercept D3D/audio calls for custom rendering or sound
 */

#include <stdio.h>
#include "recomp_env.h"
#include <stdint.h>
#include <stddef.h>   /* ptrdiff_t */
#include <stdlib.h>

/* ── ICALL trace ring buffer ───────────────────────────────── */

/*
 * These globals are written by the RECOMP_ICALL macro (defined in
 * recomp_types.h) every time an indirect call is dispatched. When a
 * crash occurs, the VEH handler or recomp_icall_fail_log() can dump
 * the last 16 call targets to help you trace what happened.
 *
 * The runtime owns them: xbox_kernel defines all three in
 * src/kernel/xbox_memory_layout.c, and recomp_types.h declares them extern.
 * Declare, do not define -- a definition here as well is a duplicate symbol,
 * and a project copied from this template failed to link on all three:
 *
 *   xbox_memory_layout.obj : error LNK2005: g_icall_count already defined
 *                            in recomp_manual.obj
 */
extern volatile uint32_t g_icall_trace[16];
extern volatile uint32_t g_icall_trace_idx;
extern volatile uint64_t g_icall_count;

typedef void (*recomp_func_t)(void);

/* ── Register state (defined in xbox_memory_layout.c) ──────── */

/* The generated header, for the register model and MEM32. The registers are
 * thread-local there, so a plain `extern uint32_t g_eax` here would not even
 * name the same object. Hand-written code names them g_eax, g_esp, ...: the
 * bare aliases are for generated files only. */
#include "gen/recomp_types.h"
#include "mods/orbit_cam.h"

/* ── Manual function overrides ─────────────────────────────── */

/*
 * Return a function pointer to override the given Xbox VA, or NULL
 * to fall through to the auto-generated dispatch table.
 *
 * This is called on every indirect call (RECOMP_ICALL) and every
 * direct call through the dispatch table, so keep it fast. A chain
 * of if-statements on uint32_t compiles to a simple comparison
 * sequence; for large override tables, consider a sorted array
 * with binary search.
 *
 * Examples of common override patterns:
 *
 *   // Trace wrapper: log entry/exit around the generated function
 *   extern void sub_00012345(void);
 *   static void traced_sub_00012345(void) {
 *       fprintf(stderr, "[TRACE] sub_00012345 entered, eax=0x%08X\n", g_eax);
 *       sub_00012345();
 *       fprintf(stderr, "[TRACE] sub_00012345 returned, eax=0x%08X\n", g_eax);
 *   }
 *
 *   // Stub: skip a function entirely (return 0 in eax)
 *   static void stub_00067890(void) {
 *       g_eax = 0;
 *   }
 *
 *   // Fix: replace a broken lifted function with correct C
 *   static void fixed_sub_000ABCDE(void) {
 *       // Read arguments from stack/registers per calling convention
 *       uint32_t arg1 = g_ecx;
 *       uint32_t arg2 = MEM32(g_esp + 4);
 *       // ... correct implementation ...
 *       g_eax = result;
 *   }
 */
recomp_func_t recomp_lookup_manual(uint32_t xbox_va)
{
    /*
     * TODO: Add your overrides here. Examples:
     *
     * if (xbox_va == 0x00012345) return traced_sub_00012345;
     * if (xbox_va == 0x00067890) return stub_00067890;
     * if (xbox_va == 0x000ABCDE) return fixed_sub_000ABCDE;
     */

    (void)xbox_va;
    return (recomp_func_t)0;
}

/* ── ICALL failure logging ─────────────────────────────────── */

/*
 * Called when RECOMP_ICALL cannot resolve a target address.
 * This usually means one of:
 *   - A vtable dispatch to an address not in the dispatch table
 *   - A function pointer loaded from uninitialized or corrupt memory
 *   - A kernel thunk address that the bridge doesn't handle
 *
 * During early bring-up you will see many of these. Most are harmless
 * (the ICALL macro pops the dummy return address and continues).
 * Focus on the ones that cause crashes or incorrect behavior.
 */
void recomp_icall_fail_log(uint32_t va)
{
    fprintf(stderr, "[ICALL] Failed to resolve VA 0x%08X (total calls: %llu)\n",
            va, (unsigned long long)g_icall_count);

    /* Dump last 16 call targets from the ring buffer */
    fprintf(stderr, "  Recent ICALL targets:\n");
    for (int i = 0; i < 16; i++) {
        int idx = (g_icall_trace_idx - 16 + i) & 15;
        if (g_icall_trace[idx])
            fprintf(stderr, "    [%2d] 0x%08X\n", i, g_icall_trace[idx]);
    }
    fflush(stderr);
}

/* An indirect call whose target is not code: a null or wild function pointer.
 *
 * Skipping these is right -- calling a data address is worse -- but skipping
 * them *silently* is not. They almost always arrive inside a loop, so the
 * symptom is a hang with no output rather than a diagnosable null vtable call.
 *
 * Rate-limited per address: a spin can produce millions of these, and the
 * useful information is which addresses occur, not how often.
 */
void recomp_icall_not_code_log(uint32_t va)
{
    enum { SLOTS = 16 };
    static uint32_t seen[SLOTS];
    static uint64_t hits[SLOTS];
    static int count;
    int i;

    for (i = 0; i < count; i++)
        if (seen[i] == va)
            break;
    if (i == count) {
        if (count == SLOTS)
            return;
        seen[count] = va;
        hits[count] = 0;
        count++;
    }
    hits[i]++;
    /* Report at 1, 10, 100, 1000 ... rather than once. A single line says a
     * wild pointer was skipped; the progression says it is being skipped in a
     * loop, which is the difference between a curiosity and the reason the
     * title is hung. */
    {
        uint64_t n = hits[i];
        while (n >= 10 && n % 10 == 0)
            n /= 10;
        if (n != 1)
            return;
    }
    fprintf(stderr, "[ICALL] target 0x%08X is not code -- skipped %llu time(s) "
                    "(null or wild function pointer, at call #%llu)\n",
            va, (unsigned long long)hits[i],
            (unsigned long long)g_icall_count);
    fflush(stderr);
}

/* ── Untranslated instructions ───────────────────────────────────────────
 *
 * The lifter emits RECOMP_UNIMPL(text, va) at every instruction it has no
 * translation for, in place of the bare comment it used to leave. The
 * instruction is still a no-op; this only stops the omission being silent.
 * RECOMP_UNIMPL_TRAP=1 aborts at the first hit, at the guest address of the
 * cause rather than wherever the damage surfaces. */
void recomp_unimpl(const char *text, uint32_t va)
{
    static int printed;
    const char *trap = recomp_env(RENV_UNIMPL_TRAP);
    int stop = trap && *trap && *trap != '0';

    if (printed < 50 || stop) {
        printed++;
        fprintf(stderr,
                "[UNIMPL] untranslated instruction REACHED: `%s` at 0x%08X"
                " (a no-op; set RECOMP_DEBUG=unimpl_trap to stop here)\n",
                text, va);
        fflush(stderr);
    }
    if (stop) abort();
}

/* ── fix.dj_stage_word: the stage after the DJ event ─────────────────────
 *
 * The override lives in fixes/dj_stage_word.c, where a test can link it
 * against stub callees. The definition and the _gen declaration stay here:
 * the recompiler's manual scan (exclude_manual in game.toml) reads only this
 * file, and the `extern void sub_0004AC80_gen(void);` line is what tells it
 * to keep the generated body under that name. */

extern void sub_0004AC80_gen(void);
extern void jsrf_dj_stage_switch(void);

void sub_0004AC80(void)
{
    jsrf_dj_stage_switch();
}

/* The title's VirtualFree, for the loader's frees of a mission buffer the
 * stage still reads (fix.mission_buffer, fixes/mission_buffer.c). */
extern void sub_00145A5D_gen(void);
extern void jsrf_mission_buffer_free(void);

void sub_00145A5D(void)
{
    jsrf_mission_buffer_free();
}

/* CRI ADX's lock helper thread, whose idle loop yields its host core where
 * guest priorities do not exclude (fix.adx_helper_yield,
 * fixes/adx_helper_yield.c). Its [FIX] line is printed from
 * readInput's wrapper below, on the main thread: the helper itself must not
 * take the CRT's stream lock, since the unlock may suspend it there. */
extern void sub_0013B180_gen(void);
extern void jsrf_adx_helper(void);
int jsrf_adx_helper_report(void);

void sub_0013B180(void)
{
    jsrf_adx_helper();
}

/* The mods' frame (mods/orbit_cam.c): the toolkit's mods run from
 * xbox_mod_frame, which must be called once per guest frame on the logic
 * thread. readInput (sub_000659C0) is the one call each pass of the main
 * loop makes (sub_00013F80: from IdleSub before the acts, or alone while
 * the loop idles), and after it the pad record the orbit reads is this
 * tick's. No hook fits: a hook does not run while every mod is off, and
 * the frame must still run then for the Mods page to turn one on.
 * The frame runs with readInput's return registers live (g_eax and the
 * rest go back to its caller): a mod's guest_call saves and restores every
 * guest register (mod.h), and a mod that writes them directly breaks
 * readInput's caller. */
extern void sub_000659C0_gen(void);
#if defined(RECOMP_ENV_HAVE_ENHANCE_KEYS) && defined(__has_include)
#  if __has_include("mod.h")
#    define JSRF_MOD_FRAME 1
void xbox_mod_frame(void);   /* mod.h, which the register macros here rename */
#  endif
#endif

void sub_000659C0(void)
{
    RECOMP_ABI_CALL(0x000659C0u, sub_000659C0_gen);
    (void)jsrf_adx_helper_report();
#ifdef JSRF_MOD_FRAME
    xbox_mod_frame();
#endif
}

/* The CPlayer exec (ecx player), wrapped for mods/orbit_cam.c's first
 * person on a button. It cannot take a hook slot: the analysis gives
 * sub_00080320 (a 0x1C-byte destructor that ends in ret 4 at 0x8033B) an
 * extent running past this entry, so the CLI refuses the hook as one that
 * would miss runs. The helpers do nothing while the mod is off. */
extern void sub_00080340_gen(void);

void sub_00080340(void)
{
    uint32_t player = g_ecx;
    struct orbit_cam_hid hid;
    int on = orbit_cam_player_pre(player, &hid);

    RECOMP_ABI_CALL(0x00080340u, sub_00080340_gen);
    if (on)
        orbit_cam_player_post(player, &hid);
}
