# Tasks

- [x] 1.1 `src/fixes/adx_helper_yield.c` and its route in `recomp_manual.c`
- [x] 1.2 `tests/adx_helper_yield_test.c`, ctest `adx_helper_yield`
- [x] 1.3 Key and docs: `recomp_env_game.h`, `main.c`, `docs/env.md`,
      `packaging/config.default.toml`
- [x] 1.4 Mac build, game ctest, pytest and ruff
- [x] 2.1 PC D3D11 goldens (native Windows) and flips/s before and after.
      The PC exe is sha256 fb8709a9e85d.
      - title, garage and dogenzaka-corn pass.
      - dogenzaka is the main-line flake: its intro and control
        frames FAIL with the key on and with it off. Over 135 s replays:

        | arm                            | dogenzaka   | flips              |
        |--------------------------------|-------------|--------------------|
        | key on                         | 1 of 3 pass | 8035 / 8055 / 8053 |
        | key off                        | 3 of 4 pass | 8049 / 8039 / 8054 / 8054 |
        | `guest_priority=0`, key on     | FAIL        | 8044               |
        | `guest_priority=0`, key off    | FAIL        | 8041               |

      - Flips/s is 58.7 in every arm. Priorities are honoured on the PC, so the
        yield path stays off there and no `[FIX]` line is logged.
      - With `guest_priority=0` the yield path runs and logs the `[FIX]` line
        once. The PC loses no flips either way, because it is not short of CPU
        the way the Deck is.
- [x] 2.1b After the review fixes (`e1250a5`, PC exe sha256
      069bec8f4fbf):
      - Mac build, ctest 4/4, pytest and ruff pass.
      - The PC title golden passes.
      - A `guest_priority=0` dogenzaka run logs the `[FIX]` line from the
        main thread and runs its 136 s without a hang (8053 flips). The
        the tracker item flake fails its intro and control frames, as before.
- [ ] 2.2 Deck A/B: 13-replay Dogenzaka series (`notes/jsrf-perf/series.sh`,
      `thrsamp.py`), with the key on and off; no long helper spin cost, fewer
      flips over 20 ms
- [ ] 2.3 Deck golden
