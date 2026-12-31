"""Closed-loop comparison for the Dec 31 axis_exponential trace (no actual input)."""
import argparse
import io
import json
from pathlib import Path
import subprocess

import numpy as np
from feedback import fit, load


def stats(result, mask, active):
    e, u = result[:, :2], result[:, 2:4]
    radius = np.linalg.norm(e[mask], axis=1)
    reverse = (u * np.roll(u, 1, axis=0) < 0).any(axis=1)
    cross = (e * np.roll(e, 1, axis=0) < 0).any(axis=1)
    # Also count direction changes separated by one or more idle steps,
    # but never compare across a loss or a hotkey reset.
    index = np.arange(len(u))[:, None]
    reset = np.maximum.accumulate(np.where(active[:, None], -1, index), axis=0)
    last = np.maximum.accumulate(np.where(u != 0, index, -1), axis=0)
    last = np.roll(last, 1, axis=0)
    last[0] = -1
    prior = np.where(last > reset, u[last, np.arange(2)], 0)
    changes = (prior*u < 0).any(axis=1)
    variation = np.abs(np.diff(u, axis=0, prepend=np.zeros((1, 2)))).sum(1)
    return dict(n=len(radius), mean=round(float(radius.mean()), 2),
                p95=round(float(np.percentile(radius, 95)), 2),
                xy_mean=np.abs(e[mask]).mean(0).round(2).tolist(),
                xy_p95=np.percentile(np.abs(e[mask]), 95, axis=0).round(2).tolist(),
                over20=int((radius > 20).sum()), within10=int((radius <= 10).sum()),
                reversals=int(reverse[mask].sum()), crossings=int(cross[mask].sum()),
                including_pauses=int(changes[mask].sum()), variation=int(variation[mask].sum()),
                clipped=int(result[mask, 4].sum()), travel=int(np.abs(u[mask]).sum()))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('trace', type=Path)
    parser.add_argument('--exe', type=Path, default=Path('build/motion_replay.exe'))
    parser.add_argument('--out', type=Path, default=Path('runs/feedback'))
    args = parser.parse_args()
    a = load(args.trace)
    a = a[(a[:, 0] >= 70573) & (a[:, 0] <= 91174)]
    if not np.array_equal(a[:, 0], np.arange(70573, 91175)):
        raise ValueError('Trace needs contiguous frames 70573 to 91174')
    armed = (a[:, 6] == 1) & (a[:, 7] == 1)
    active = armed & np.isfinite(a[:, 4:6]).all(1)
    sent = a[:, 20] > 0
    if not np.allclose(a[active, 11:18], [4, .8, .4, 9.9, .74, 200, 0]):
        raise ValueError('Reference controller settings do not match')
    split = len(a)//2
    model = fit(a[:split])
    inputs = io.StringIO()
    np.savetxt(inputs, np.c_[active, armed, a[:, 1], np.where(sent, a[:, 20], a[:, 2]),
                             a[:, 3], np.nan_to_num(a[:, 4:6]), a[:, 18:20]], fmt='%.12g')
    args.out.mkdir(parents=True, exist_ok=True)
    masks = {'all_targets': active, 'second_half': active & (np.arange(len(a)) >= split),
             'consecutive_sent': sent & np.r_[False, sent[:-1]]}
    report = dict(trace=args.trace.name, fit_until=int(a[split-1, 0]), model=model,
                  sent=int(sent.sum()), metrics={})
    for name, params in [('old', '4 .8 9.9 .4'), ('feedback', '5 .55 2.4 .7'),
                         ('retuned', '5 .68 4 1'), ('budget', '6 .68 4 1')]:
        # Verify the reference against logged inputs before applying camera response.
        for closed in (False, True):
            header = ' '.join(f'{c} {w} {g if closed else 0}' for c, w, g in model)
            data = subprocess.check_output([args.exe, '--closed'], text=True,
                                           input=f'{header} {params}\n'+inputs.getvalue())
            result = np.loadtxt(io.StringIO(data))
            tag = name if closed else name+'_fixed'
            if tag == 'old_fixed':
                mismatch = (result[:, 2:4] != a[:, 18:20]).any(1)
                report['baseline_mismatch'] = int(mismatch.sum())
                if mismatch.any():
                    raise ValueError('Reference did not reproduce recorded sends')
            report['metrics'][tag] = {k: stats(result, mask, active) for k, mask in masks.items()}
            np.savetxt(args.out/(tag+'.csv'), np.c_[a[:, 0], result], delimiter=',',
                       header='frame,x,y,dx,dy,clipped', comments='', fmt='%.8g')
            print(tag, report['metrics'][tag]['all_targets'])
    print('reference mismatches:', report['baseline_mismatch'])
    (args.out/'budget.json').write_text(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
