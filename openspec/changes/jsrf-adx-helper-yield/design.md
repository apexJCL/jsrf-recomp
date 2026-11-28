# Design

## Where the yield goes
`sub_0013B180` is 21 instructions: test the flag, then
`loop: counter++; if (!flag) goto loop`, then the thread's exit
(`MEM32(0x25EFC4) = 1`, `sub_00147E4E(0xF0000001)`). Nothing else reads the
counter (`0x25EFA8`): it appears only in this loop.

The override runs the loop in C and then calls the generated body. With the
flag set, the body's first test jumps straight to the exit, so the exit
path stays generated code. If priorities become honoured mid-loop (a config
reload), the body simply goes on spinning as stock.

The C loop counts and tests in stock's order (count, then test the flag),
so the counter ends where stock's would.

The switch is one way. Once the generated body runs, the helper stays in
stock's spin until it exits; it never goes back to yielding, even when
priorities stop being honoured later (`xbox_GuestPriorityReloadConfig`
after a failed pin). The next resume of a stopped helper starts in the
override again. Stock's spin is the console's behaviour, so this path costs
CPU on that host but is not wrong.

## Nothing on the resumed path takes a host lock
The unlock may suspend the helper at any instruction. Any lock it holds
then stays held until the next lock call resumes it. If the thread that
would make that call blocks on the same lock first, the game hangs. That is
the `jsrf-spin-waits` deadlock class. So:
- The helper only stores a word (`adx_yielded`) and never writes to stderr.
  The one `[FIX]` line is printed by `jsrf_adx_helper_report`, from
  readInput's wrapper on the main thread (`recomp_manual.c`). A CRT stream
  lock (a CRITICAL_SECTION on Windows) held by a suspended helper would
  block the main thread's next `fprintf`.
- `xbox_GuestPriorityOn` is an interlocked read of a cached value. After
  `xbox_GuestPriorityReloadConfig`, the first caller recomputes it through
  `recomp_env`, and getenv takes the CRT's environment lock. The
  per-frame report calls it too, so the main thread recomputes it within a
  frame, and the helper is unlikely to be the caller that recomputes.

The yield sits after the back-edge check (`RECOMP_BACK_EDGE(0x13B1A2)`, the
guest CPU lock's quantum hand-over), in the same place as stock's back edge.

## Why gate on `xbox_GuestPriorityOn`
The toolkit already decides, per host, whether the title's priorities reach
its host threads: only on native Windows, with the guest
threads pinned to one core and no guest CPU lock. There a time-critical
locker and a HIGHEST helper exclude the normal threads, as the ADX lock
expects, and `SwitchToThread` would let a lower thread run on that core.
Everywhere else the priorities are not set at all, so the helper already
shares the core with everything; the yield only changes the share.

## Why `SwitchToThread`
- Under Wine it is `NtYieldExecution`, a bare `sched_yield`. On the
  toolkit's POSIX shim it is `sched_yield`. Neither takes a lock, unlike
  `xbox_SpinWait` (the `jsrf-spin-waits` deadlock).
- Under Linux CFS a yield lets a runnable peer on the same core run first,
  which is the guest main thread here. The helper still runs when nothing
  else wants the core, as on the console.
- `jsrf_host_yield` sits in `main.c`, which has the host headers, so the
  fix and its test need none.

## Expected effect
- Deck (Wine): while the helper is resumed, the main thread keeps close to
  its 930-950 ms/s of run time instead of 549-695, and the helper's share
  drops. The flips over 20 ms should follow the spin seconds down.
- Native Windows: no change (the generated body runs).
- macOS: the helper never stops there (the shim cannot suspend another
  thread), so it now yields for the whole session.
  Since the tracker item it parks at the loop's back edge once the unlock
  suspended it (`xbox_GuestSuspendPoint`), on macOS and native Linux both;
  the generated body has no such point, so `RECOMP_FIX_ADX_HELPER_YIELD=0`
  or `RECOMP_GUEST_PRIORITY=2` brings the session-long spin back there.
