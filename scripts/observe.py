"""Replay a path-10 frames.csv against logged future points. No OS input."""
import argparse
import csv
import io
from pathlib import Path
import subprocess
import numpy as np


def load(path, start):
    rows = []
    segment = 0
    last = None
    with path.open() as f:
        reader = csv.reader(f)
        header = next(reader)
        col = {key: i for i, key in enumerate(header)}
        for i, row in enumerate(reader):
            if row[col['local_time']] < start:
                continue
            if row[col['reason']] == 'repeat':
                continue
            if (row[col['path']] != '10' or row[col['aim']] != '1' or
                    row[col['armed']] != '1' or not row[col['error_x']]):
                last = None
                continue
            xy = [float(row[col['error_'+axis]]) for axis in 'xy']
            restart = last is None or row[col['lock_state']] != '2'
            segment += restart
            # Old logs lack the producer's desktop counter. Only omit clear repeats.
            present = int(row[col['accumulated']]) > 0 or float(row[col['present_age_ms']]) >= 0
            fresh = 'fresh' in col or present or int(row[col['capture_skipped']]) or xy != last
            last = xy
            gap = int(row[col['blue_x']])-int(row[col['red_x']])
            keys = int(row[col['held']]) if 'held' in col else 0
            rows.append([segment, i, int(restart), float(row[col['ready_ms']]), *xy,
                         *[float(row[col['camera_'+a]]) for a in 'xy'], gap, keys, int(bool(fresh)),
                         int(present or 'fresh' in col), *[float(row[col[k+'_'+a]])
                         for k in ('lead','hand_pending','auto_pending') for a in 'xy']])
    if not rows:
        raise SystemExit('No active sync targets in period')
    return np.array(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('frames', type=Path)
    parser.add_argument('--start', default='')
    args = parser.parse_args()
    data = load(args.frames, args.start)
    group, index, restart, t = data[:, :4].T
    xy, old, pending = data[:, 4:6], data[:, 12:14], data[:, 14:16]+data[:, 16:18]
    age = t-t[np.maximum.accumulate(np.where(restart, np.arange(len(t)), 0))]
    observed = np.flatnonzero(data[:, 11])
    if len(observed)<2:
        raise SystemExit('Too few observations')
    src = observed[age[observed]>=150]
    m = np.clip(np.searchsorted(t[observed], t[src]+50), 1, len(observed)-1)
    m -= (abs(t[observed[m]]-t[src]-50)>abs(t[observed[m-1]]-t[src]-50)).astype(int)
    dst = observed[m]
    valid = (group[src]==group[dst]) & (abs(t[dst]-t[src]-50)<=9)
    src, dst = src[valid], dst[valid]
    if not len(src):
        raise SystemExit('No sustained pairs at 50 +/- 9 ms')
    actual = xy[dst]-xy[src]
    def report(label, lead):
        error = np.linalg.norm(actual-(lead[src]-pending[src]), axis=1)
        print(label, 'n, mean, p95 (px)')
        for name, mask in [('all', np.ones(len(src), bool)), ('near20', np.linalg.norm(xy[src], axis=1)<=20),
                           ('capped', (abs(old[src])>=39.99).any(axis=1)), ('large', data[src,8]>=440)]:
            if mask.any():
                print(name, mask.sum(), round(error[mask].mean(), 3), round(np.percentile(error[mask],95), 3))
    report('logged', old)
    for mode in ('no_keys', 'recorded', 'synthetic_stress'):
        a = data[:, 2:11].copy()
        if mode=='no_keys':
            a[:,7] = 0
        elif mode=='synthetic_stress':
            a[:,7] = np.where(index//5%2, 1, 2)+4*(index%7==0)+8*(index%11==0)
        elif not a[:,7].any():
            continue
        stream = io.StringIO()
        np.savetxt(stream, a, fmt='%d %.4f %.4f %.4f %.4f %.4f %d %d %d')
        output = subprocess.check_output(['build/sync_replay.exe', '--observe'], input=stream.getvalue(), text=True)
        replay = np.loadtxt(io.StringIO(output))
        print(mode, 'not continued', sum(replay[src,0]!=2), 'key cuts', sum((replay[src,3:]>0).any(1)))
        report(mode, replay[:,1:3])


if __name__=='__main__':
    main()
