#!/usr/bin/env python3
"""Tests for scripts/title_segments.py on a made-up log (the segments split
at their anchors, the frame rates, the walker and D3D11 figures, the host
presents from the present #N checkpoints, the counters over a segment) and
on short excerpts of real logs: D3D11 and Metal from the baseline
runs, and a Metal 2D blits line, so the patterns follow what the backends
print.

  python3 scripts/test_title_segments.py
  python3 -m pytest scripts/test_title_segments.py

Exit 0 when every test passes.
"""

import json
import os
import re
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import title_segments as ts  # noqa: E402

SCENE = {
    "scene": {"start": {"min_batches": 100, "hold_flips": 3, "fallback_s": 99}},
    "segment": [
        {"name": "intro", "anchor": "first", "from_s": 0, "to_s": 10},
        {"name": "title", "anchor": "start", "from_s": 0},
    ],
}


# bench-logs/20261110-153414 (PC, D3D11, stock 1x): the first six flips, the
# trace lines only. Present #1 comes in flip 1; [D3D11-PROF] keys by present.
D3D11_HEAD = """\
[PACING] flip 1 t_us 1150493205812 batches 0
[d3d11] present #1: surface 0x0030C000 (walker said 0x0030C000), 1 clears, 0 draws, 0 skipped, 0 culled, 0 texture uploads, 0 rehashes, 0 combiner shaders, 3 zclears, 0 depth-tested draws, 0 render-target textures, 0 stale drops, 0 evictions lost, 0 target grows, 0 partial clears
[d3d11] shaders: 0 compiled (0.0 ms), 3 from the cache (0.6 ms), 0 cache misses, 0 damaged entries, 0 failed stores
[PB-PERF] flip 1 wall 0.00 ms walk 220.71 ms (draw 0.00, decode 214.15) methods 824 batches 0 present 6.56 kicks 2 kickwait 0.52 stops 0 draws 0
[PACING] flip 2 t_us 1150493242399 batches 1
[PB-PERF] flip 2 wall 32.54 ms walk 5.41 ms (draw 1.32, decode 1.59) methods 581 batches 1 present 2.50 kicks 2 kickwait 222.37 stops 0 draws 1
[PACING] flip 3 t_us 1150493257121 batches 1
[D3D11-PROF] flip 2 gpu 0.143 ms present 1.038 ms
[D3D11-PROF] flip 3 gpu 0.053 ms present 0.108 ms
[PB-PERF] flip 3 wall 14.60 ms walk 4.26 ms (draw 0.39, decode 1.82) methods 562 batches 1 present 2.04 kicks 1 kickwait 0.00 stops 0 draws 1
[PACING] flip 4 t_us 1150493265196 batches 1
[PB-PERF] flip 4 wall 7.17 ms walk 2.99 ms (draw 0.08, decode 1.58) methods 562 batches 1 present 1.33 kicks 1 kickwait 0.00 stops 0 draws 1
[PACING] flip 5 t_us 1150493269263 batches 1
[D3D11-PROF] flip 4 gpu 0.050 ms present 0.030 ms
[D3D11-PROF] flip 5 gpu 0.042 ms present 0.026 ms
[PB-PERF] flip 5 wall 4.55 ms walk 3.45 ms (draw 0.07, decode 1.43) methods 562 batches 1 present 1.95 kicks 1 kickwait 0.05 stops 0 draws 1
[PACING] flip 6 t_us 1150493285655 batches 1
[PB-PERF] flip 6 wall 15.54 ms walk 2.51 ms (draw 0.13, decode 1.27) methods 562 batches 1 present 1.11 kicks 1 kickwait 2.58 stops 0 draws 1
"""

# runs/title-perf-363/mac-s1a0 (Metal, 1x): flips 297-302 around present
# #300, which closes the first 300-flip [metal] prof window.
METAL_300 = """\
[PACING] flip 297 t_us 1763284674514 batches 4
[PB-PERF] flip 297 wall 15.18 ms walk 0.97 ms (draw 0.12, decode 0.21) methods 1511 batches 4 present 0.64 kicks 2 kickwait 13.28 stops 0 draws 4
[PACING] flip 298 t_us 1763284691138 batches 4
[PB-PERF] flip 298 wall 18.11 ms walk 2.44 ms (draw 0.12, decode 0.23) methods 1511 batches 4 present 2.09 kicks 2 kickwait 16.12 stops 0 draws 4
[PACING] flip 299 t_us 1763284707713 batches 4
[PB-PERF] flip 299 wall 15.12 ms walk 0.97 ms (draw 0.13, decode 0.20) methods 1511 batches 4 present 0.64 kicks 2 kickwait 15.96 stops 0 draws 4
[PACING] flip 300 t_us 1763284724288 batches 4
[metal] present #300: surface 0x0030C000 (drawn here), 882 clears, 1049 draws (1049 vertex-program), 0 skipped, 0 culled, 1 texture uploads, 290 rehashes, 0 write-backs (lazy), 0 decode syncs, 0 pitch-alias binds, 0 stale drops, 0 evictions lost, 0 grows, 0 partial clears; shaders 1 vs + 3 fs, 0 compile errors; 601 z-clears, 750 depth draws, 299 rt binds (0 self copies); 300 window presents (CAMetalLayer slots); 600 flushes, 0 at GET_REPORT
[metal] prof 300 flips: on_flip 1.130 ms = wait 1.072 + hostrb 0.000 + wb 0.000 + winrb 0.000 + winpush 0.000 + blit 0.045 (+rest); gpu 0.805 ms over 2.0 cmd buffers/flip; 0 write-backs, 0 decode syncs, 0 pitch-alias binds; rt ownership hashes 0.048 ms/flip
[PB-PERF] flip 300 wall 17.68 ms walk 2.13 ms (draw 0.18, decode 0.17) methods 1511 batches 4 present 1.77 kicks 2 kickwait 16.14 stops 0 draws 4
[PACING] flip 301 t_us 1763284741967 batches 4
[PB-PERF] flip 301 wall 16.36 ms walk 0.69 ms (draw 0.11, decode 0.12) methods 1514 batches 4 present 0.46 kicks 4 kickwait 16.39 stops 0 draws 4
[PACING] flip 302 t_us 1763284757651 batches 4
[PB-PERF] flip 302 wall 17.14 ms walk 2.15 ms (draw 0.11, decode 0.13) methods 1511 batches 4 present 1.91 kicks 2 kickwait 15.27 stops 0 draws 4
"""

# bench-logs/20261105-063205-metal-story (Metal): a present #N line and the
# 2D blits line that follows it when the backend copied targets.
METAL_BLITS = """\
[PACING] flip 4200 t_us 1000000 batches 2250
[metal] present #4200: surface 0x0313C000 (drawn here), 4654 clears, 3551189 draws (3551189 vertex-program), 0 skipped, 0 culled, 733 texture uploads, 81197 rehashes, 669 write-backs (lazy), 226 decode syncs, 0 pitch-alias binds, 3 stale drops, 0 evictions lost, 0 grows, 0 partial clears; shaders 23 vs + 5 fs, 0 compile errors; 4658 z-clears, 1388929 depth draws, 15368 rt binds (0 self copies); 0 window presents (texture readback); 7416 flushes, 2985 at GET_REPORT
[metal] present #4200: 2D blits 1 target copies, 0 in guest memory
"""

FROM_FIRST = {"segment": [{"name": "all", "anchor": "first", "from_s": 0}]}


def make_log(skip_every=0):
    """10 s of an intro (4 batches, 60 fps), then 10 s of a title (500
    batches, 30 fps), with a present #N checkpoint every 60 presents. With
    skip_every, the backend skips one present in that many title flips."""
    lines, t, f, presents = [], 0, 0, 0
    draws = rehashes = 0
    for k in range(1200):
        title = k >= 600
        f += 1
        t += 33333 if title else 16667
        lines.append("[PACING] flip %d t_us %d batches %d" % (f, t, 500 if title else 4))
        lines.append(
            "[PB-PERF] flip %d wall 1.0 ms walk %.1f ms (draw %.1f, decode 1.0) other 0.1 ms "
            "kickwait %.1f ms draws %d" % (f, 8.0 if title else 2.0, 3.0, 5.0, 300 if title else 3)
        )
        if title and skip_every and k % skip_every == 0:
            continue
        presents += 1
        draws += 300 if title else 3
        rehashes += 80 if title else 1
        lines.append(
            "[D3D11-PROF] flip %d gpu %.1f ms present 0.05 ms" % (presents, 6.0 if title else 0.1)
        )
        if presents % 60 == 0:
            lines.append(
                "[d3d11] present #%d: surface 0x0030C000 (walker said 0x0030C000), 1 clears, "
                "%d draws, 0 skipped, 0 culled, 2 texture uploads, %d rehashes, 3 combiner "
                "shaders, 0 zclears, 0 render-target textures" % (presents, draws, rehashes)
            )
            lines.append(
                "[d3d11] shaders: %d compiled (%.1f ms), 0 from the cache"
                % (presents // 60, 2.5 * (presents // 60))
            )
    return "\n".join(lines) + "\n"


def drop_flips(text, gone):
    """text without the [PACING] and [PB-PERF] lines of the flips in gone."""
    keep = []
    for line in text.splitlines():
        m = re.match(r"\[(PACING|PB-PERF)\] flip (\d+) ", line)
        if not (m and int(m.group(2)) in gone):
            keep.append(line)
    return "\n".join(keep) + "\n"


class TitleSegments(unittest.TestCase):
    def test_parse(self):
        flips, walker, d11p, metal, marks = ts.parse(make_log())
        self.assertEqual(len(flips), 1200)
        self.assertEqual(walker[1], (2.0, 3.0, 1.0, 5.0, 3))
        self.assertEqual(d11p[700], (6.0, 0.05))
        self.assertEqual(metal, [])
        self.assertEqual(len(marks), 20)
        self.assertEqual(marks[0][:2], (59, 60))
        self.assertEqual(marks[0][2]["shaders compiled"], 1)
        self.assertEqual(marks[0][2]["shader compile ms"], 2.5)

    def test_segments(self):
        rows = dict(ts.split(make_log(), SCENE)[0])
        intro, title = rows["intro"], rows["title"]
        self.assertEqual(intro["guest_fps"], 60.0)
        self.assertEqual(intro["host_fps"], 60.0)
        self.assertEqual(intro["walk_ms_p50"], 2.0)
        self.assertEqual(intro["gpu_ms_p50"], 0.1)
        self.assertEqual(intro["hitches"], 0)
        self.assertEqual(title["guest_fps"], 30.0)
        self.assertEqual(title["frame_ms_p50"], 33.33)
        self.assertEqual(title["batches_p50"], 500)
        self.assertEqual(title["draws_p50"], 300)
        self.assertEqual(title["kickwait_ms_p50"], 5.0)
        self.assertEqual(title["gpu_ms_p50"], 6.0)
        self.assertEqual(title["draws_per_flip"], 300.0)
        self.assertEqual(title["rehashes_per_flip"], 80.0)
        self.assertIs(intro["cut_short"], False)

    def flip_rows(self, segments, text=None):
        rows, problems = ts.split(text or make_log(), {"segment": segments})
        return dict(rows), problems

    def test_flip_bounds(self):
        # Flips 1-600 are the intro, 601-1200 the title: cut by flip number.
        rows, problems = self.flip_rows(
            [
                {"name": "intro", "from_flip": 1, "to_flip": 601},
                {"name": "title", "from_flip": 601},
                {"name": "late", "from_flip": 1100, "to_flip": 1300},
            ]
        )
        self.assertEqual(problems, [])
        self.assertEqual(rows["intro"]["flips"], 600)
        self.assertEqual(rows["intro"]["batches_p50"], 4)
        self.assertEqual(rows["title"]["batches_p50"], 500)
        self.assertIs(rows["intro"]["cut_short"], False)
        self.assertIs(rows["title"]["cut_short"], False)
        self.assertIs(rows["late"]["cut_short"], True)

    def test_flip_to_only(self):
        # from_flip omitted: from the start of the log, which is not cut short.
        rows, _ = self.flip_rows([{"name": "intro", "to_flip": 601}])
        self.assertEqual(rows["intro"]["flips"], 600)
        self.assertIs(rows["intro"]["cut_short"], False)

    def test_flip_past_log(self):
        rows, problems = self.flip_rows([{"name": "gone", "from_flip": 5000, "to_flip": 6000}])
        self.assertIsNone(rows["gone"])
        self.assertEqual(problems, [])

    def test_flip_gap(self):
        # Flips 300-399 missing from the log: the bounds land on the flips
        # that are there.
        text = drop_flips(make_log(), range(300, 400))
        rows, _ = self.flip_rows([{"name": "mid", "from_flip": 350, "to_flip": 501}], text)
        self.assertEqual(rows["mid"]["flips"], 101)
        self.assertIs(rows["mid"]["cut_short"], False)

    def test_flip_log_starts_late(self):
        text = drop_flips(make_log(), range(1, 101))
        rows, _ = self.flip_rows([{"name": "intro", "from_flip": 1, "to_flip": 601}], text)
        self.assertEqual(rows["intro"]["flips"], 500)
        self.assertIs(rows["intro"]["cut_short"], True)

    def test_flip_and_time_refused(self):
        rows, problems = self.flip_rows([{"name": "both", "from_flip": 1, "to_s": 5}])
        self.assertIsNone(rows["both"])
        self.assertEqual(problems, ["segment both: mixes flip and time bounds"])

    def test_first_present_counts(self):
        # from_s 0: present #1 maps to flip index 0 and its GPU sample counts.
        # The intro is its first 10 s: flip indices 0-599, a sample each.
        intro = dict(ts.split(make_log(), SCENE)[0])["intro"]
        self.assertEqual(intro["flips"], 600)
        self.assertEqual(intro["gpu_samples"], 600)

    def test_host_presents_below_flips(self):
        # One present skipped in every 10 title flips: 27 host presents a second.
        title = dict(ts.split(make_log(skip_every=10), SCENE)[0])["title"]
        self.assertEqual(title["guest_fps"], 30.0)
        self.assertAlmostEqual(title["host_fps"], 27.0, delta=0.6)

    def test_find_start(self):
        flips = [(i, i * 16667, 4 if i < 5 else 500) for i in range(10)]
        self.assertEqual(ts.find_start(flips, {"min_batches": 100, "hold_flips": 3}), 5)
        self.assertEqual(ts.find_start(flips, {"min_batches": 900, "fallback_s": 0.05}), 3)
        self.assertIsNone(ts.find_start(flips, {"min_batches": 900}))

    def test_missing_anchor(self):
        # No start edge: the title is not in the log, the intro still is.
        log = "[PACING] flip 1 t_us 0 batches 4\n[PACING] flip 2 t_us 16667 batches 4\n"
        rows, problems = ts.split(
            log, {"scene": {"start": {"min_batches": 100}}, "segment": SCENE["segment"]}
        )
        rows = dict(rows)
        self.assertEqual(rows["intro"]["flips"], 2)
        self.assertIsNone(rows["title"])
        self.assertEqual(problems, ["segment title: anchor start is not in the log"])
        with self.assertRaises(ValueError):
            ts.split("", SCENE)

    def test_d3d11_excerpt(self):
        flips, walker, d11p, metal, marks = ts.parse(D3D11_HEAD)
        self.assertEqual(len(flips), 6)
        self.assertEqual(walker[2], (5.41, 1.32, 1.59, 222.37, 1))
        self.assertEqual(sorted(d11p), [2, 3, 4, 5])
        self.assertEqual(d11p[2], (0.143, 1.038))
        self.assertEqual(metal, [])
        self.assertEqual(len(marks), 1)
        self.assertEqual(marks[0][:2], (0, 1))
        self.assertEqual(marks[0][2]["draws"], 0)
        self.assertEqual(marks[0][2]["shaders compiled"], 0)
        self.assertEqual(marks[0][2]["shader compile ms"], 0.0)
        # Present n is flip index n - 1 here: present #1 printed in flip 1.
        self.assertEqual([ts.present_index(marks, n) for n in (1, 2, 5)], [0, 1, 4])
        f = dict(ts.split(D3D11_HEAD, FROM_FIRST)[0])["all"]
        self.assertEqual(f["flips"], 6)
        self.assertEqual(f["gpu_samples"], 4)
        self.assertEqual(f["gpu_ms_p50"], 0.05)
        self.assertEqual(f["host_fps"], f["guest_fps"])
        self.assertEqual(f["draws_p50"], 1)
        self.assertIsInstance(f["batches_p50"], int)

    def test_metal_excerpt(self):
        flips, walker, d11p, metal, marks = ts.parse(METAL_300)
        self.assertEqual(len(flips), 6)
        self.assertEqual(walker[300], (2.13, 0.18, 0.17, 16.14, 4))
        self.assertEqual(d11p, {})
        self.assertEqual(metal, [(300, 0.805, 0)])
        self.assertEqual(marks[0][:2], (3, 300))
        self.assertEqual(marks[0][2]["draws"], 1049)
        self.assertEqual(marks[0][2]["texture uploads"], 1)
        self.assertEqual(marks[0][2]["rehashes"], 290)
        self.assertNotIn("render-target textures", marks[0][2])
        self.assertEqual(ts.present_index(marks, 300), 3)
        rows = ts.split(METAL_300, FROM_FIRST)[0]
        f = dict(rows)["all"]
        self.assertAlmostEqual(f["guest_fps"], 60.1, delta=0.05)
        self.assertEqual(f["host_fps"], f["guest_fps"])
        # The window ends at index 3 but began 296 flips before the excerpt.
        self.assertEqual(f["metal_windows"], 0)
        self.assertIsNone(f["metal_gpu_ms"])
        self.assertIn("no whole window", ts.table(rows))

    def test_metal_blits(self):
        marks = ts.parse(METAL_BLITS)[4]
        self.assertEqual(marks[0][1], 4200)
        self.assertEqual(marks[0][2]["target copies"], 1)
        self.assertEqual(marks[0][2]["draws"], 3551189)

    def test_metal_whole_windows(self):
        # 900 flips at 60 fps, a window closing at presents 300, 600 and 900
        # (indices 299, 599, 899). [250, 900) holds only the last two whole.
        flips = [(i + 1, i * 16667, 4) for i in range(900)]
        marks = [(299, 300, {})]
        metal = [(300, 1.0, 1), (600, 2.0, 2), (900, 4.0, 4)]
        f = ts.segment(flips, {}, {}, metal, marks, 250, 900)
        self.assertEqual(f["metal_windows"], 2)
        self.assertEqual(f["metal_gpu_ms"], 3.0)
        self.assertEqual(f["metal_writebacks"], 6)
        self.assertEqual(ts.segment(flips, {}, {}, metal, marks, 0, 299)["metal_windows"], 0)
        self.assertEqual(ts.segment(flips, {}, {}, metal, marks, 0, 300)["metal_windows"], 1)

    def test_cut_short_log(self):
        # The excerpt is 0.08 s long: a 1 s segment is cut short, one from
        # 5 s is not in it, and without a start edge the title is missing.
        scene = {
            "scene": {"start": {"min_batches": 100, "hold_flips": 3}},
            "segment": [
                {"name": "intro", "anchor": "first", "from_s": 0, "to_s": 1},
                {"name": "later", "anchor": "first", "from_s": 5, "to_s": 6},
                {"name": "title", "anchor": "start", "from_s": 0},
            ],
        }
        rows, problems = ts.split(D3D11_HEAD, scene)
        got = dict(rows)
        self.assertIs(got["intro"]["cut_short"], True)
        self.assertEqual(got["intro"]["flips"], 6)
        self.assertIsNone(got["later"])
        self.assertIsNone(got["title"])
        self.assertEqual(len(problems), 1)
        text = ts.table(rows)
        self.assertIn("| intro (cut short) |", text)
        self.assertIn("| later | (not in the log) |", text)

    def test_main(self):
        if ts.tomllib is None:
            self.skipTest("needs tomllib")
        with tempfile.TemporaryDirectory() as d:
            log = os.path.join(d, "game-stdio.log")
            out = os.path.join(d, "out.json")
            with open(log, "w") as f:
                f.write(make_log())
            self.assertEqual(ts.main([log, "--json", out]), 0)
            with open(out) as f:
                got = json.load(f)
            self.assertEqual(set(got), {"intro", "title-in", "title"})
            # A log cut off in the first second, before the scene's segments
            # and its start edge: every segment is null in the JSON, exit 1.
            short = os.path.join(d, "short.log")
            with open(short, "w") as f:
                f.write(D3D11_HEAD)
            self.assertEqual(ts.main([short, "--json", out]), 1)
            with open(out) as f:
                got = json.load(f)
            self.assertIsNone(got["title"])
            self.assertIsNone(got["title-in"])
            self.assertIsNone(got["intro"])
            empty = os.path.join(d, "empty.log")
            open(empty, "w").close()
            self.assertEqual(ts.main([empty]), 1)


if __name__ == "__main__":
    unittest.main()
