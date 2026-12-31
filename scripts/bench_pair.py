"""Replay a 1440p recording through pair_replay --context with simulated output."""
import argparse
import csv
import json
from pathlib import Path
import subprocess
import time

import cv2
import numpy as np

from check_pair import replay, root
from python_test.skull_pair import live_trace


FIELDS = ("frame,pairs,x,y,dx,dy,native_ms,python_ms,red_count,searches,"
          "matched,outside,red_ms,blue_ms,points").split(",")
SEGMENTS = [(n, 120) for n in (1920, 6420, 6540, 6660, 7560, 9450, 9720)]


def crops(cap, spans, size):
    x, y = (2560-size)//2, (1440-size)//2
    for first, count in spans:
        cap.set(cv2.CAP_PROP_POS_FRAMES, first)
        for n in range(first, first+count):
            ok, img = cap.read()
            if not ok or round(cap.get(cv2.CAP_PROP_POS_FRAMES)) != n+1:
                raise RuntimeError(f"Could not decode frame {n}")
            yield n, cv2.cvtColor(img[y:y+size, x:x+size], cv2.COLOR_BGR2BGRA)


def measure(proc, cap, spans, batch, wide=False, steady=False):
    from itertools import islice
    red, blue = float(np.float32(.79)), float(np.float32(.64))
    size, width, height = (1280, 640, 768) if wide else (1000, 392, 392)
    if steady:
        size, width, height = 1280, 512, 360
    stream = crops(cap, spans, size)
    warm = False
    while group := list(islice(stream, batch)):
        if not warm:
            for _ in range(8):
                replay(proc, group[0][1])
            warm = True
        # The native process still measures each frame individually. Decode
        # and reference validation only run between groups of native calls.
        results = [replay(proc, crop) for _, crop in group]
        for (n, crop), result in zip(group, results):
            start = time.perf_counter()
            trace = live_trace(crop, size, size, 1440, red, blue, width, height)
            ms = (time.perf_counter()-start)*1000
            if result[0] != len(trace[0]) or (
                    result[1] >= 0 and result[1:3] not in [p[:2] for p in trace[0]]):
                raise RuntimeError(f"Native/Python mismatch at frame {n}")
            yield (n, *result, ms, *trace[1:], json.dumps(trace[0]))
        del group


def read(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        return list(csv.DictReader(stream))


def report(path, baseline):
    rows = read(path)
    ref = read(baseline) if baseline else rows
    if not rows or [r["frame"] for r in rows] != [r["frame"] for r in ref]:
        raise ValueError("Empty or different frame sequence")
    for label, values in (("all", rows), ("baseline-positive", [
            r for r, old in zip(rows, ref) if int(old["pairs"]) > 0])):
        if values:
            times = np.array([float(r["native_ms"]) for r in values])
            print(label, len(values), "mean/p50/p95/p99/max ms",
                  np.round([times.mean(), *np.percentile(times, [50, 95, 99, 100])], 4))
    if baseline:
        changed = [r["frame"] for r, old in zip(rows, ref)
                   if any(r[k] != old[k] for k in FIELDS if not k.endswith("_ms"))]
        if changed:
            raise SystemExit(f"{len(changed)} changed frames; first ten: {changed[:10]}")
        print("All non-timing fields match.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=Path)
    parser.add_argument("video", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--segments", action="store_true", help="Seven 120-frame clips instead of 1800–3902")
    parser.add_argument("--baseline", type=Path)
    region = parser.add_mutually_exclusive_group()
    region.add_argument("--steady", action="store_true", help="1280 capture with 512x360 torso region")
    region.add_argument("--wide", action="store_true", help="1280 capture with 640x768 torso region")
    parser.add_argument("--batch", type=int, default=1, choices=range(1, 129), metavar="1..128",
                        help="Predecode this many crops per group (4 or 6.6 MB per crop)")
    args = parser.parse_args()
    cap = cv2.VideoCapture(str(args.video))
    try:
        if (cap.get(cv2.CAP_PROP_FRAME_WIDTH), cap.get(cv2.CAP_PROP_FRAME_HEIGHT)) != (2560, 1440):
            parser.error("Expected a readable 2560x1440 recording")
        with args.output.open("x", newline="", encoding="utf-8") as out, subprocess.Popen(
                [str(args.exe.resolve()), "--steady" if args.steady else "--wide" if args.wide else "--context"], cwd=root,
                stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc:
            writer = csv.writer(out)
            writer.writerow(FIELDS)
            writer.writerows(measure(proc, cap, SEGMENTS if args.segments else [(1800, 2103)], args.batch, args.wide, args.steady))
            proc.stdin.close()
            if proc.wait(timeout=15):
                raise RuntimeError("Native replay failed")
    finally:
        cap.release()
    report(args.output, args.baseline)


if __name__ == "__main__":
    main()
