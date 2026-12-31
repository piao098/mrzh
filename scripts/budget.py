"""Closed-loop comparison for Dec 31 traces (no actual input)."""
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
    session = parser.add_mutually_exclusive_group()
    session.add_argument('--fine', action='store_true', help='22:14–22:18 budget session')
    session.add_argument('--close', choices=('2303','2313'), help='Dec 31 fine controller replay')
    parser.add_argument('--out', type=Path)
    args = parser.parse_args()
    args.out = args.out or (Path('runs/close')/args.close if args.close else
                            Path('runs/fine' if args.fine else 'runs/feedback'))
    first,last = (9142,45159) if args.fine else (70573,91174)
    if args.close:
        first,last = {'2303':(196600,204637),'2313':(280200,282762)}[args.close]
    a = load(args.trace, last)
    if args.close:
        calibration = a[(a[:,0]>=14147)&(a[:,0]<=33420)]
    a = a[a[:, 0] >= first]
    if not np.array_equal(a[:, 0], np.arange(first, last+1)):
        raise ValueError(f'Trace needs contiguous frames {first} to {last}')
    armed = (a[:, 6] == 1) & (a[:, 7] == 1)
    active = armed & np.isfinite(a[:, 4:6]).all(1)
    sent = a[:, 20] > 0
    reference = [6,.68,1,4,.74,200,0] if args.fine else [4,.8,.4,9.9,.74,200,0]
    if args.close:
        reference = [7,.68,1,4,1,200,0]
    if not np.allclose(a[active, 11:18], reference):
        raise ValueError('Reference controller settings do not match')
    split = len(a)//2
    if not args.close:
        calibration = a[:split]
    model = fit(calibration)
    inputs = io.StringIO()
    np.savetxt(inputs, np.c_[active, armed, a[:, 1], np.where(sent, a[:, 20], a[:, 2]),
                             a[:, 3], np.nan_to_num(a[:, 4:6]), a[:, 18:20]], fmt='%.12g')
    args.out.mkdir(parents=True, exist_ok=True)
    masks = {'all_targets': active, 'second_half': active & (np.arange(len(a)) >= split),
             'consecutive_sent': sent & np.r_[False, sent[:-1]]}
    if args.fine or args.close:
        start = np.maximum.accumulate(np.where(active & ~np.r_[False, active[:-1]],a[:,1],0))
        masks['tracking'] = active & (a[:,21]>0) & (a[:,1]-start>=300)
        masks['fresh'] = active & (a[:,21]>0)
    if args.close:
        radius = np.linalg.norm(a[:,4:6],axis=1)
        small_y = active & (np.abs(a[:,5])>=5) & (np.abs(a[:,5])<=10)
        masks.update(near=active & (radius<=20), small_y=small_y, near_y=small_y & (radius<=20))
    report = dict(trace=args.trace.name, fit_until=int(calibration[-1, 0]), model=model,
                  sent=int(sent.sum()), metrics={})
    profiles = [('old','4 .8 9.9 .4',.74), ('feedback','5 .55 2.4 .7',.74),
                ('retuned','5 .68 4 1',.74), ('budget','6 .68 4 1',.74)]
    if args.fine:
        profiles = [profiles[-1], ('y_only','6 .68 4 1',1.), ('fine','7 .68 4 1',1.)]
    if args.close:
        profiles = [('fine','7 .68 4 1',1.), ('close_range','8 .68 4 1',1.), ('rapid','9 .68 4 1',1.)]
    for name, params, scale in profiles:
        # Verify the reference against logged inputs before applying camera response.
        for closed in (False, True):
            header = ' '.join(f'{c} {w} {g if closed else 0}' for c, w, g in model)
            data = subprocess.check_output([args.exe, '--closed',str(scale)], text=True,
                                           input=f'{header} {params}\n'+inputs.getvalue())
            result = np.loadtxt(io.StringIO(data))
            tag = name if closed else name+'_fixed'
            if not closed and name == profiles[0][0]:
                mismatch = (result[:, 2:4] != a[:, 18:20]).any(1)
                report['baseline_mismatch'] = int(mismatch.sum())
                if mismatch.any():
                    raise ValueError(f'Original send mismatch at {a[mismatch,0][:10]} ({mismatch.sum()} frames)')
            report['metrics'][tag] = {k: stats(result, mask, active) for k, mask in masks.items() if mask.any()}
            if args.close:
                for key, metrics in report['metrics'][tag].items():
                    values = result[masks[key]]
                    metrics['y_sent'] = int(np.count_nonzero(values[:,3]))
                    metrics['within20'] = metrics['n'] - metrics['over20']
            np.savetxt(args.out/(tag+'.csv'), np.c_[a[:, 0], result], delimiter=',',
                       header='frame,x,y,dx,dy,clipped', comments='', fmt='%.8g')
            print(tag, report['metrics'][tag]['all_targets'])
    print('reference mismatches:', report['baseline_mismatch'])
    (args.out/'budget.json').write_text(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
