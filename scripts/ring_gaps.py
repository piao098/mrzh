"""Replay a 2560x1440 recording in order, scoring only gaps in the strict baseline."""
import argparse
from collections import Counter
import json
import math
from pathlib import Path
import sys
import time

import cv2
import numpy as np

root = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(root), str(root / "build")]
from python_test.skull_pair import RingTrace


def replay(path, output):
    cap = cv2.VideoCapture(str(path))
    fps = cap.get(cv2.CAP_PROP_FPS)
    if fps <= 0 or (cap.get(3), cap.get(4)) != (2560, 1440):
        raise ValueError("需要 2560×1440 原始录像")
    trace = RingTrace()
    costs, checks, rows = [], [], []
    cv2.setNumThreads(1)
    with output.open("w", encoding="utf8") as log:
        while True:
            ok, image = cap.read()
            if not ok:
                break
            i = len(rows)
            frame = cv2.cvtColor(image[80:1360, 640:1920], cv2.COLOR_BGR2BGRA)
            start = time.perf_counter()
            result = trace(frame, 1280, 1280, 1440, .79, .64, 512, 360, i*1000/fps)
            costs.append(1000*(time.perf_counter()-start))
            points, red, _, _, outside, _, _, side, rays, ms = result
            if ms:
                checks.append(ms)
            rows.append(([] if side else points, "O" if outside else "B" if red else "R", side))
            print(json.dumps([i, *result, costs[-1]], default=float), file=log)
    if len(rows) != round(cap.get(cv2.CAP_PROP_FRAME_COUNT)):
        raise RuntimeError(f"录像提前结束，读取 {len(rows)} 帧")
    cap.release()
    last = None
    totals = Counter()
    for i, (points, _, _) in enumerate(rows):
        if not points:
            continue
        if last is not None and 4 <= i-last <= 18:
            distance, a, b = min(((math.dist(a[:2], b[:2]), a, b)
                                  for a in rows[last][0] for b in points), key=lambda v: v[0])
            if a[-1] and b[-1] and distance <= 80 and abs((b[5]-b[3])/(a[5]-a[3])-1) <= .10:
                gap = rows[last+1:i]
                totals["segments"] += 1
                totals["improved"] += any(side for _, _, side in gap)
                totals["complete"] += all(side for _, _, side in gap)
                for _, kind, side in gap:
                    totals[kind] += 1
                    totals[kind+"_found"] += bool(side)
        last = i
    totals["lost"] = totals["R"] + totals["B"] - totals["R_found"] - totals["B_found"]
    print(dict(totals))
    for title, values in (("all", costs), ("arc", checks)):
        if values:
            print(title, len(values), "avg/p95 ms", np.mean(values), np.percentile(values, 95))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("video", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    replay(args.video, args.output)
