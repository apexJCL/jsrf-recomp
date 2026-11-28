#!/usr/bin/env python3
"""Per-segment figures for the title intro bench (config/bench/intro.toml,
The tracker item): boot to the title with no input, then split the run log into the
scene's segments (the logos and the movie, the title coming in, the title
with PRESS START) and give each its frame rate and frame cost.

  python3 scripts/title_segments.py LOG [--scene TOML] [--json OUT]

LOG is a run's game-stdio.log (or any log with the traces). The run needs
RECOMP_TRACE=pacing=all; flip adds the walker's split, d3d11_prof=all the
D3D11 GPU span and Present time, metal_prof Metal's 300-flip GPU summary.

Per segment:
  - guest_fps: the title's flips that reached the walker ([PACING] flip), a
    second;
  - host_fps: the backend's Present calls a second. Its present #N line
    (every 300 presents) comes in the present of the [PACING] flip just
    before it, so each one gives presents minus flips at that flip; the
    segment's host presents are its flips plus the change in that offset.
    Equal to guest_fps unless the backend skips or adds presents;
  - frame ms (the interval between flips) p50/p95/p99 and hitches (frames
    over 1.5x the segment's median);
  - the walker's walk, draw, decode and kickwait ms p50 ([PB-PERF]);
  - batches and draws per flip p50;
  - D3D11: the GPU span and the Present call's ms p50/p95 ([D3D11-PROF])
    and the number of samples;
    Metal: the mean GPU ms and the write-backs of the 300-flip windows
    ([metal] prof) that lie whole inside the segment. A window that crosses
    an edge mixes two segments, so it is left out, not weighted; a segment
    shorter than a window, or one no window fits in, reads "no whole
    window";
  - the backend's counters over the segment (draws, texture uploads,
    rehashes, combiner shaders, render-target binds, 2D target copies,
    shader compiles and their ms), from the present #N lines inside it (every 300
    presents, 5 s at 60 fps), scaled to the segment's length.

Segments are [[segment]] tables in the scene: name, anchor ("first": the
first flip; "start": the scene's [scene.start] edge, the first flip of
min_batches or more held hold_flips flips), from_s and to_s after the
anchor (to_s omitted: the end of the log). Or, instead of the times,
from_flip and to_flip: guest flip numbers ([PACING] flip N, the f<N> of
a flip-timed pad replay, config/bench/dogenzaka.toml), from_flip
omitted for the start of the log, to_flip exclusive and omitted for its
end. Flip numbers are absolute, so a flip segment takes no anchor; one
that mixes flip and time bounds is refused.

A segment the log ends inside, or a flip segment the log begins inside,
is marked cut short; one wholly outside the log, or whose anchor is not
in the log, reads "not in the log". Exit 0, or 1 when the log has no
flips or a segment is refused or its anchor is not in it (the other
segments are still reported).

Interim: this lives in the game repo until the tracker item moves per-segment
figures into xboxrecomp-cli's bench-matrix, which then takes the
[[segment]] schema above (name, anchor "first" or "start", from_s, to_s,
from_flip, to_flip) as it is, and this script goes. find_start, pct and
HITCH_X mirror bench_matrix.py's; keep them in step until then.
"""

import argparse
import bisect
import json
import math
import os
import re
import statistics
import sys

try:
    import tomllib
except ImportError:  # Python < 3.11: the scene is read only if tomllib exists
    tomllib = None

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCENE = os.path.join(ROOT, "config", "bench", "intro.toml")

PACING_RE = re.compile(r"^\[PACING\] flip (\d+) t_us (\d+) batches (\d+)")
PBPERF_RE = re.compile(
    r"^\[PB-PERF\] flip (\d+) wall [\d.]+ ms walk ([\d.]+) ms \(draw ([\d.]+), decode ([-\d.]+)\)"
    r".* kickwait ([\d.]+)(?:.* draws (\d+))?"
)
D11P_RE = re.compile(r"^\[D3D11-PROF\] flip (\d+) gpu ([\d.]+) ms present ([\d.]+) ms")
METALP_RE = re.compile(
    r"^\[metal\] prof (\d+) flips: on_flip ([\d.]+) ms.* gpu ([\d.]+) ms over ([\d.]+) cmd"
    r" buffers/flip; (\d+) write-backs"
)
PRESENT_RE = re.compile(r"^\[(?:d3d11|metal)\] present #(\d+): surface")
COUNTER_RE = re.compile(
    r"(\d+) (draws|texture uploads|rehashes|combiner shaders|render-target textures)\b"
)
BLITS_RE = re.compile(
    r"^\[(?:d3d11|metal)\] present #(\d+): 2D blits (\d+) target copies, (\d+) in guest"
)
SHADERS_RE = re.compile(r"^\[(?:d3d11|metal)\] shaders: (\d+) compiled(?: \(([\d.]+) ms\))?")
COUNTERS = (
    "draws",
    "texture uploads",
    "rehashes",
    "combiner shaders",
    "render-target textures",
    "target copies",
    "shaders compiled",
    "shader compile ms",
)

# A hitch: a frame over 1.5x the segment's median, as bench-matrix counts them.
HITCH_X = 1.5
# Metal's [metal] prof line sums a fixed window of presents and prints at its
# last one (nv2a_pb_metal.m: s_pa.n == 300).
METAL_WINDOW = 300


def parse(text):
    """The log's series: flips [(flip, t_us, batches)], walker {flip: (walk,
    draw, decode, kickwait, draws)}, d3d11 {present: (gpu, present_ms)},
    metal [(present, gpu, write-backs)], and checkpoints [(flip index,
    present, {counter: value})]: the index in flips of the last flip before
    the present #N line, which the backend prints in that flip's present."""
    flips, walker, d11p, metal, marks = [], {}, {}, [], []
    cur = None  # the checkpoint the present #N line opened
    for line in text.splitlines():
        m = PACING_RE.match(line)
        if m:
            f, t, b = map(int, m.groups())
            flips.append((f, t, b))
            continue
        m = PBPERF_RE.match(line)
        if m:
            g = m.groups()
            walker[int(g[0])] = (
                float(g[1]),
                float(g[2]),
                float(g[3]),
                float(g[4]),
                int(g[5]) if g[5] else None,
            )
            continue
        m = D11P_RE.match(line)
        if m:
            d11p[int(m.group(1))] = (float(m.group(2)), float(m.group(3)))
            continue
        m = METALP_RE.match(line)
        if m:
            metal.append((int(m.group(1)), float(m.group(3)), int(m.group(5))))
            continue
        m = BLITS_RE.match(line)
        if m:
            if cur and cur[1] == int(m.group(1)):
                cur[2]["target copies"] = int(m.group(2))
            continue
        m = PRESENT_RE.match(line)
        if m and flips:
            vals = {name: int(v) for v, name in COUNTER_RE.findall(line)}
            cur = (len(flips) - 1, int(m.group(1)), vals)
            marks.append(cur)
            continue
        m = SHADERS_RE.match(line)
        if m and cur:
            cur[2]["shaders compiled"] = int(m.group(1))
            if m.group(2):
                cur[2]["shader compile ms"] = float(m.group(2))
    return flips, walker, d11p, metal, marks


def find_start(flips, start):
    """The index of the scene's first flip, as bench-matrix finds it: the
    first flip of min_batches or more whose next hold_flips flips have a
    median of min_batches or more; else the first at fallback_s after the
    first flip; else None."""
    mb = start.get("min_batches")
    hold = max(1, int(start.get("hold_flips", 1)))
    if mb is not None:
        for i, f in enumerate(flips):
            if f[2] >= mb and statistics.median(x[2] for x in flips[i : i + hold]) >= mb:
                return i
    if "fallback_s" in start and flips:
        t = flips[0][1] + start["fallback_s"] * 1e6
        for i, f in enumerate(flips):
            if f[1] >= t:
                return i
    return None


def pct(vals, p):
    """Nearest-rank percentile of unsorted values, None when empty."""
    if not vals:
        return None
    s = sorted(vals)
    return s[max(1, min(len(s), math.ceil(p / 100.0 * len(s)))) - 1]


def med(vals):
    return statistics.median(vals) if vals else None


def med_count(vals):
    """The median of counts: an int when whole (an even count's median of
    two equal values), else one decimal."""
    m = med(vals)
    if m is None:
        return None
    return int(m) if m == int(m) else round(m, 1)


def offset(marks, i):
    """Host presents minus flips at flip index i: from the last checkpoint
    at or before it, else the first after it (None without checkpoints).
    Constant while the backend presents every flip."""
    if not marks:
        return None
    k = bisect.bisect_right([m[0] for m in marks], i) - 1
    m = marks[max(k, 0)]
    return m[1] - m[0]


def delta(marks, i0, i1, key):
    """A cumulative counter's rise over flips [i0, i1): between the first
    checkpoint at or after i0 and the last before i1, scaled to the whole
    segment (None with fewer than two checkpoints inside, or when one
    lacks the counter)."""
    inside = [m for m in marks if i0 <= m[0] < i1 and key in m[2]]
    if len(inside) < 2 or inside[-1][0] == inside[0][0]:
        return None
    a, b = inside[0], inside[-1]
    return (b[2][key] - a[2][key]) * (i1 - i0) / (b[0] - a[0])


def present_index(marks, n):
    """The flip index of host present #n (None without checkpoints)."""
    if not marks:
        return None
    k = bisect.bisect_right([m[1] for m in marks], n) - 1
    m = marks[max(k, 0)]
    return n - (m[1] - m[0])


def inside(i, i0, i1):
    """Flip index i (None when unknown) is in [i0, i1)."""
    return i is not None and i0 <= i < i1


def r(v, nd=2):
    return None if v is None else round(v, nd)


def segment(flips, walker, d11p, metal, marks, i0, i1):
    """The figures of flips[i0:i1] (i1 exclusive)."""
    seg = flips[i0:i1]
    if len(seg) < 2:
        return None
    t0, t1 = seg[0][1], seg[-1][1]
    span = (t1 - t0) / 1e6
    ft = [(seg[k][1] - seg[k - 1][1]) / 1000.0 for k in range(1, len(seg))]
    m50 = med(ft)
    nums = [f for f, _, _ in seg]
    w = [walker[f] for f in nums if f in walker]
    out = {
        "flips": len(seg),
        "span_s": r(span, 1),
        "guest_fps": r((len(seg) - 1) / span if span > 0 else None, 1),
        "frame_ms_p50": r(m50),
        "frame_ms_p95": r(pct(ft, 95)),
        "frame_ms_p99": r(pct(ft, 99)),
        "hitches": sum(1 for x in ft if m50 and x > HITCH_X * m50),
        "batches_p50": med_count([b for _, _, b in seg]),
        "walk_ms_p50": r(med([x[0] for x in w])),
        "walk_ms_p95": r(pct([x[0] for x in w], 95)),
        "draw_ms_p50": r(med([x[1] for x in w])),
        "decode_ms_p50": r(med([x[2] for x in w])),
        "kickwait_ms_p50": r(med([x[3] for x in w])),
        "draws_p50": med_count([x[4] for x in w if x[4] is not None]),
    }
    oa, ob = offset(marks, i0), offset(marks, i1 - 1)
    if None not in (oa, ob) and span > 0:
        out["host_fps"] = r((len(seg) - 1 + ob - oa) / span, 1)
    else:
        out["host_fps"] = None
    if d11p:
        g = [v for n, v in d11p.items() if inside(present_index(marks, n), i0, i1)]
        out["gpu_samples"] = len(g)
        out["gpu_ms_p50"] = r(med([x[0] for x in g]))
        out["gpu_ms_p95"] = r(pct([x[0] for x in g], 95))
        out["present_ms_p50"] = r(med([x[1] for x in g]), 3)
        out["present_ms_p95"] = r(pct([x[1] for x in g], 95), 3)
    if metal:
        # The window's first flip is METAL_WINDOW - 1 before the one it ends at.
        g = [x for x in metal if inside(present_index(marks, x[0]), i0 + METAL_WINDOW - 1, i1)]
        out["metal_windows"] = len(g)
        out["metal_gpu_ms"] = r(statistics.mean([x[1] for x in g])) if g else None
        out["metal_writebacks"] = sum(x[2] for x in g) if g else None
    for c in COUNTERS:
        key = c.replace(" ", "_").replace("-", "_")
        d = delta(marks, i0, i1, c)
        out[key] = None if d is None else round(d, 1 if c.endswith(" ms") else None)
        if out[key] is not None and span > 0 and c in ("draws", "rehashes", "texture uploads"):
            out[key + "_per_flip"] = r(out[key] / max(1, len(seg)), 1)
    return out


def split(text, scene):
    """([(name, figures)], problems) for the scene's segments in the log.
    figures is None for a segment not in the log; problems lists the
    segments whose anchor the log lacks (their figures are None too)."""
    flips, walker, d11p, metal, marks = parse(text)
    if not flips:
        raise ValueError("no [PACING] flip lines: run with RECOMP_TRACE=pacing=all")
    anchors = {"first": 0}
    s = find_start(flips, scene.get("scene", {}).get("start", {}))
    if s is not None:
        anchors["start"] = s
    times = [f[1] for f in flips]
    nums = [f[0] for f in flips]
    out, problems = [], []
    for sg in scene.get("segment", []):
        by_flip = "from_flip" in sg or "to_flip" in sg
        if by_flip and ("from_s" in sg or "to_s" in sg):
            problems.append("segment %s: mixes flip and time bounds" % sg["name"])
            out.append((sg["name"], None))
            continue
        if by_flip:
            # A flip-timed pad replay lands on the same guest flips in every
            # run, whatever the loads took: cut by flip number, not time.
            # Flip numbers are absolute, so no anchor applies.
            start, end = sg.get("from_flip", 0), sg.get("to_flip")
            i0 = bisect.bisect_left(nums, start)
            i1 = len(flips) if end is None else bisect.bisect_left(nums, end)
            f = segment(flips, walker, d11p, metal, marks, i0, i1)
            if f is not None:
                # The log began after the segment did, or ended before it did.
                late = "from_flip" in sg and start < nums[0]
                f["cut_short"] = late or (end is not None and i1 == len(flips))
            out.append((sg["name"], f))
            continue
        a = sg.get("anchor", "first")
        if a not in anchors:
            problems.append("segment %s: anchor %s is not in the log" % (sg["name"], a))
            out.append((sg["name"], None))
            continue
        ta = flips[anchors[a]][1]
        i0 = bisect.bisect_left(times, ta + sg.get("from_s", 0) * 1e6)
        end = sg.get("to_s")
        i1 = len(flips) if end is None else bisect.bisect_left(times, ta + end * 1e6)
        f = segment(flips, walker, d11p, metal, marks, i0, i1)
        if f is not None and end is not None:
            # The log ended before the segment did: the figures cover only part.
            f["cut_short"] = i1 == len(flips)
        out.append((sg["name"], f))
    return out, problems


COLUMNS = (
    ("guest_fps", "guest/s"),
    ("host_fps", "host/s"),
    ("frame_ms_p50", "ms p50"),
    ("frame_ms_p99", "ms p99"),
    ("hitches", "hitch"),
    ("walk_ms_p50", "walk"),
    ("draw_ms_p50", "draw"),
    ("decode_ms_p50", "decode"),
    ("kickwait_ms_p50", "kickwait"),
    ("draws_p50", "draws"),
    ("gpu_ms_p50", "gpu"),
    ("present_ms_p50", "present"),
    ("metal_gpu_ms", "mtl gpu"),
)


def table(rows):
    def shown(f, k):
        return f and (f.get(k) is not None or (k == "metal_gpu_ms" and "metal_windows" in f))

    cols = [c for c in COLUMNS if any(shown(f, c[0]) for _, f in rows)]
    lines = ["| segment | " + " | ".join(h for _, h in cols) + " |"]
    lines.append("|---" * (len(cols) + 1) + "|")
    for name, f in rows:
        if not f:
            lines.append("| %s | (not in the log) |" % name)
            continue
        cells = []
        for k, _ in cols:
            if k == "metal_gpu_ms" and f.get("metal_windows") == 0:
                cells.append("no whole window")
            else:
                cells.append("-" if f.get(k) is None else str(f[k]))
        tag = " (cut short)" if f.get("cut_short") else ""
        lines.append("| %s%s | %s |" % (name, tag, " | ".join(cells)))
    return "\n".join(lines)


def load_scene(path):
    if tomllib is None:
        raise SystemExit("reading %s needs Python 3.11 (tomllib)" % path)
    with open(path, "rb") as f:
        return tomllib.load(f)


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("log")
    p.add_argument("--scene", default=SCENE)
    p.add_argument("--json", help="also write the figures here")
    a = p.parse_args(argv)
    with open(a.log, errors="replace") as f:
        text = f.read()
    try:
        rows, problems = split(text, load_scene(a.scene))
    except ValueError as e:
        print("title_segments: %s" % e, file=sys.stderr)
        return 1
    print(table(rows))
    for e in problems:
        print("title_segments: %s" % e, file=sys.stderr)
    if a.json:
        with open(a.json, "w") as f:
            json.dump({n: v for n, v in rows}, f, indent=1)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
