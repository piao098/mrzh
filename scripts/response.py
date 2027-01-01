"""Offline comparison of program calibration runs. Never opens a device."""
import argparse
import csv
import json
from pathlib import Path
import sys

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from python_test.camera import fit


def stats(values):
    values = np.asarray(values)
    if not len(values):
        return {"n": 0}
    return dict(n=len(values), mean=round(float(values.mean()), 3),
                p95=round(float(np.percentile(values, 95)), 3))


def measure(path):
    z = np.loadtxt(path, delimiter=",", skiprows=1, ndmin=2)
    if z.shape[1] < 12:
        raise ValueError("present_ms missing; use a recent program calibration")
    with (path.parent / "frames.csv").open() as file:
        header = next(file).strip().split(",")
        names = ["ready_ms", "present_age_ms", "capture_skipped", "probe"]
        names += [k for k in ("pump_ms", "settings_ms", "prior_calibration_ms",
                              "prior_visual_ms") if k in header]
        frames = np.loadtxt((line for line in file if line.endswith("\n")), delimiter=",",
                            usecols=[header.index(k) for k in names], ndmin=2)
    with (path.parent / "moves.csv").open() as file:
        moves = np.array([[float(row[k]) for k in ("send_ms", "sent_x", "sent_y")]
                          for row in csv.DictReader(file)
                          if row.get("status") == "sent" and row.get("error") == "0"])
    counts = np.diff(z[:, 4:6], axis=0)
    i = np.flatnonzero(counts.any(axis=1))
    if not len(i) or not len(moves):
        raise ValueError("no program sends")
    sent = z[i+1, 10]
    # The calibration uses the steady clock, trace files use the session origin.
    # Pair the whole sequence, even if earlier moves occurred in this session.
    for j in np.flatnonzero((moves[:, 1:] == counts[i[0]]).all(axis=1)):
        candidate = moves[j:j+len(i)]
        if np.array_equal(candidate[:, 1:], counts[i]) and np.ptp(sent-candidate[:, 0]) < .002:
            offset = np.median(sent-candidate[:, 0])
            break
    else:
        raise ValueError("unmatched sends; finish the session or check dropped records")
    loc = np.searchsorted(frames[:, 0], z[:, 0]-offset-.01)
    if loc[-1] >= len(frames) or np.max(abs(frames[loc, 0]+offset-z[:, 0])) > .01:
        raise ValueError("frame log incomplete or not aligned")
    rows = frames[loc]
    time = z[:, 11]
    if (np.any(time <= 0) or np.any(np.diff(time) <= 0) or
            np.max(abs(z[:, 0]-rows[:, 1]-time)) > .01 or not rows[i, 3].all()):
        raise ValueError("missing or inconsistent presentation timestamps")
    presented = z.copy()
    presented[:, 0] = time
    result = fit(presented)[1]
    scene = np.diff(z[:, 6:8], axis=0, prepend=z[:1, 6:8])
    quality = z[:, 8]
    events = []
    for k in np.flatnonzero(np.r_[True, np.diff(sent) > 75]):
        source = i[k]
        axis = abs(counts[source]).argmax()
        shift = scene[:, axis] * np.sign(counts[source, axis])
        direct = (shift > 1.5) & (quality > .5)
        change = direct | (quality < .85)
        dt = time - sent[k]
        window = (dt > 0) & (dt <= 45)
        before_next = time < (sent[k+1] if k+1 < len(sent) else np.inf)
        hit = np.flatnonzero(change & window)
        confirmed = np.flatnonzero(direct & window & before_next)
        event = dict(sent_ms=float(sent[k]), pre_change=bool(np.any(change & (dt > -45) & (dt <= 0))))
        if len(hit):
            n = hit[0]
            event.update(first_change_ms=float(dt[n]), total_proxy_ms=float(time[n]-time[source]),
                         skipped=int(rows[n, 2]), before_next=bool(before_next[n]))
        if len(confirmed):
            event["direction_ms"] = float(dt[confirmed[0]])
        events.append(event)
    def metric(key, group):
        return stats([e[key] for e in group if key in e])
    return dict(source=str(path), presentation_fit_ms=float(result[2]) or None,
                source_to_send=stats(sent-time[i]), starts=len(events),
                pre_changes=sum(e["pre_change"] for e in events),
                first_change_proxy=metric("first_change_ms", events),
                total_proxy=metric("total_proxy_ms", events),
                direction_before_next=metric("direction_ms", events),
                total_by_skips={str(n): metric("total_proxy_ms", [e for e in events
                                if e.get("skipped") == n]) for n in sorted(
                                    {e["skipped"] for e in events if "skipped" in e})},
                stages={name: stats(rows[:, j]) for j, name in enumerate(names[4:], 4)},
                events=events)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="*", type=Path)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    files = args.files or sorted((ROOT/"runs/trace").glob("*/calibration-*.csv"),
                                 key=lambda p: p.stat().st_mtime)[-1:]
    if not files:
        parser.error("No calibration found")
    results = [measure(p) for p in files]
    if args.out:
        args.out.write_text(json.dumps(results, indent=2), encoding="utf8")
    for run in results:
        print(json.dumps({k: v for k, v in run.items() if k != "events"}, indent=2))
