/*
 * recomp_env_game.h - this game's own environment keys, added to the
 * toolkit's table (xboxrecomp src/platform/recomp_env.h, which includes this
 * file when RECOMP_ENV_HAVE_GAME_KEYS is defined; CMakeLists.txt sets it on
 * the recomp_env target). Same row format: X(ID, TIER, NAME, LEGACY, HELP).
 * Inventory with meanings: docs/env.md.
 */
#ifndef RECOMP_ENV_GAME_H
#define RECOMP_ENV_GAME_H

#define RECOMP_ENV_GAME_KEYS(X) \
    X(FIX_DJ_STAGE_WORD, CONFIG, "RECOMP_FIX_DJ_STAGE_WORD", NULL, "fixes: fix.dj_stage_word, the stage switch after the DJ event uses the word cached at setup when the freed record no longer holds a stage word, on (default) or off (1/0, true/false, yes/no)") \
    X(FIX_MISSION_BUFFER, CONFIG, "RECOMP_FIX_MISSION_BUFFER", NULL, "fixes: fix.mission_buffer, a loader release does not free the mission buffer a type-0 entry still uses, on (default) or off (1/0, true/false, yes/no)") \
    X(FIX_ADX_HELPER_YIELD, CONFIG, "RECOMP_FIX_ADX_HELPER_YIELD", NULL, "fixes: fix.adx_helper_yield, CRI ADX's lock helper yields its host core while it idles where guest priorities do not exclude (the toolkit's xbox_GuestPriorityPolicy: honoured only natively on Windows, pinned to one core, with no guest CPU lock), on (default) or off (1/0, true/false, yes/no)") \
    X(ORBIT_CAM, CONFIG, "RECOMP_ORBIT_CAM", NULL, "mods: mods.orbit_cam.enable, the right stick turns and tilts the chase camera and first person moves to a button, off (default) or on")

/* RUN_AHEAD 0: the KickOff lockstep, only for the goldens' flip-timed
 * captures; the game itself runs as well with run-ahead on. With the
 * toolkit's default run-ahead (64) the same picture lands one flip
 * earlier, so dogenzaka-intro and dogenzaka-control capture a neighbouring
 * frame and FAIL (MAE 7.7 and 5.7 against the reference's 0.08 and 0.10 one
 * flip away). That is a capture shift, not a render change. The tracker item
 * anchors the two scenarios and then drops this; RECOMP_DEBUG=run_ahead=64
 * is the A/B. Tested first, since the public pin may predate the default. */
#ifdef RECOMP_ENV_HAVE_RUN_AHEAD_DEFAULT
#define RECOMP_ENV_GAME_DEFAULTS(D) D(RUN_AHEAD, "0")
#endif

#endif /* RECOMP_ENV_GAME_H */
