"""Refit the ring projection. Optionally replay the labelled 1440p recording."""
import argparse
import csv
import sys
from pathlib import Path
from time import perf_counter

import cv2
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / "build")]
from python_test.skull_pair import chest_drop, detect_pairs, live_trace, torso_drop


def fit(rows):
    train = np.array([(d, y) for _, _, _, d, y, group in rows if group == "fit"])
    k, b = np.polyfit(np.log(train[:, 0]/200), np.log(train[:, 1]), 1)
    print(f"fit n={len(train)}: {np.exp(b):.5f} * (gap/200) ** {k:.5f}")
    for name, fn in (("skull", torso_drop), ("ring", chest_drop)):
        e = np.array([fn(d, 1440)-y for _, _, _, d, y, group in rows if group == "test"])
        print(f"{name} test n={len(e)} bias={e.mean():.2f} MAE={abs(e).mean():.2f} "
              f"P95={np.percentile(abs(e), 95):.2f} px")


def replay(video, rows, output):
    cap = cv2.VideoCapture(str(video))
    if (cap.get(3), cap.get(4)) != (2560, 1440):
        raise ValueError("Expected original 2560x1440 footage")
    labels = {}
    for n, x, y, d, drop, group in rows:
        labels.setdefault(n, []).append((x-640, y-80, d, drop, group))
    tiles, errors, times = [], [], []
    found = 0
    output.mkdir(parents=True, exist_ok=True)
    with (output/"replay.csv").open("w", newline="") as log:
        writer = csv.writer(log)
        writer.writerow(("frame", "rings", "skulls", "inside_focus", "ms", "labels", "matched"))
        for n in range(int(cap.get(7))):
            if not cap.grab():
                raise RuntimeError(f"decode failed at {n}")
            if n % 12:
                continue
            frame = cap.retrieve()[1][80:1360, 640:1920]
            pixels = cv2.cvtColor(frame, cv2.COLOR_BGR2BGRA)
            start = perf_counter()
            points = live_trace(pixels, 1280, 1280, 1440, .79, .64, 512, 360)[0]
            times.append((perf_counter()-start)*1000)
            pairs = detect_pairs(frame, screen_height=1440)
            rings = [p for p in pairs if p.red.evidence == "ring"]
            matched = 0
            for x, y, d, drop, group in labels.get(n, []):
                pair = next((p for p in rings if abs(p.torso_x-x) <= 4 and abs(p.bar_y-y) <= 4
                             and abs(p.blue_x-p.red.x-d) <= 6), None)
                if not pair or pair.torso_y is None:
                    continue
                matched += 1
                if group == "test":
                    errors.append(pair.torso_y-y-drop)
                    tiles.append(tile(frame, pair, n))
            found += matched
            writer.writerow((n, len(rings), len(pairs)-len(rings), len(points),
                             round(times[-1], 4), len(labels.get(n, [])), matched))
    cap.release()
    print(f"matched {found}/{len(rows)}; {len(times)} calls mean/p95 ms "
          f"{np.mean(times):.3f}/{np.percentile(times,95):.3f}")
    if tiles:
        e = np.abs(errors)
        print(f"replayed test n={len(e)} MAE/P95 {e.mean():.2f}/{np.percentile(e,95):.2f} px")
        tiles += [np.zeros_like(tiles[0])] * (-len(tiles) % 4)
        cv2.imwrite(str(output/"chest.jpg"), np.vstack(
            [np.hstack(tiles[i:i+4]) for i in range(0, len(tiles), 4)]))


def tile(frame, pair, n):
    s = 228 / (pair.blue_x-pair.red.x)
    transform = np.float32([[s, 0, 160-s*pair.torso_x], [0, s, 54-s*pair.bar_y]])
    img = cv2.warpAffine(frame, transform, (320, 254))
    point = (160, round(54+s*(pair.torso_y-pair.bar_y)))
    for ink, width in [((0, 0, 0), 4), ((55, 255, 100), 2)]:
        cv2.drawMarker(img, point, ink, cv2.MARKER_CROSS, 15, width, cv2.LINE_AA)
    img[-22:] = 22
    cv2.putText(img, f"#{n}   gap {pair.blue_x-pair.red.x}px",
                (10, 248), 0, .48, (240, 240, 240), 1, cv2.LINE_AA)
    return img


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("video", nargs="?", type=Path)
    cli.add_argument("--out", type=Path, default=ROOT/"runs"/"chest")
    args = cli.parse_args()
    with (ROOT/"data"/"chest.csv").open() as stream:
        reader = csv.reader(stream)
        next(reader)
        rows = [(*map(int, row[:5]), row[5]) for row in reader]
    fit(rows)
    if args.video:
        cv2.setNumThreads(1)
        replay(args.video, rows, args.out)
