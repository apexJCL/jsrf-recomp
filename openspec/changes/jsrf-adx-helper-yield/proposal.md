# jsrf-adx-helper-yield

## Why
The tracker item found the cause of the Deck's one-in-ten slow Dogenzaka replay
(51.3 flips/s, 2166 flips over 20 ms, against about 56 and 342-860).

- CRI ADX's lock (`sub_0013B0A0`) raises its caller to time critical and,
  at depth 0->1, resumes a helper thread (`sub_0013B180`,
  `while (!flag) counter++`). The unlock (`sub_0013B0E0`) suspends it at
  1->0.
- The helper is created at HIGHEST (`sub_0013B330`). On the console's one
  CPU it runs only while the time-critical locker blocks, and it keeps
  every lower thread off the CPU meanwhile.
- JSRF pins every guest thread to one host core (`RECOMP_GUEST_CPUS=one`).
  Under Wine the title's priorities do not exclude, so while the helper is
  resumed it is a plain peer of the guest main thread on that core. It
  takes 430-650 ms of each second, and the main thread waits 290-440 ms/s
  in the run queue.
- Every replay resumes it at about 26 s, for 0-35 s. In the slow run it
  stayed resumed for 83 s, to the end.

The tracker item found the same loop. The earlier spin-wait lowering of it
(`jsrf-spin-waits`) deadlocked the boot under Proton, because the unlock
suspended the helper inside `xbox_SpinWait`'s host lock.

## What changes
- `src/fixes/adx_helper_yield.c`, routed from `src/recomp_manual.c`,
  overrides `sub_0013B180`. The generated body stays as
  `sub_0013B180_gen`.
- A new key, `fix.adx_helper_yield` (`RECOMP_FIX_ADX_HELPER_YIELD`),
  default on. With it on, and where the toolkit's priority policy says the
  title's priorities are not honoured (`xbox_GuestPriorityOn() == 0`:
  Wine, macOS, or a guest CPU lock), the loop runs in C: it bumps the
  counter as stock does, keeps the guest CPU's back edge check, and yields
  the host thread (`SwitchToThread`) after each pass. Once the flag is set,
  or priorities start being honoured, the generated body takes over and
  runs the thread's exit or the stock spin.
- Where priorities are honoured (native Windows, pinned, no guest CPU
  lock) the generated body runs from the start: there the spin is what
  keeps lower threads out, as on the console.
- Nothing on the helper's resumed path takes a host lock, the CRT's
  stream lock included, so the unlock may suspend the helper anywhere in it.
  The one `[FIX]` line is printed from the main thread.
- `tests/adx_helper_yield_test.c`, ctest `adx_helper_yield`.
- Docs: a `docs/env.md` row, a `packaging/config.default.toml` entry, the
  `src/env/recomp_env_game.h` row and the `main.c` comment.

## Out of scope
- Why the helper sometimes stays resumed (the tracker item's open question: a lost
  update of the lock depth `0x25EFA0` between two guest threads on one host
  core). The yield cuts the cost of a long spin, not its length. The trace
  and atomic depth updates are separate follow-ups.
- A toolkit-level yield at every back edge of a resumed-but-idle thread,
  or a POSIX suspend that parks the thread (the shim only counts a
  suspend of another thread, so on macOS the helper never stops).
