"""Paired offline comparison on the Dec 31 rapid trace. No real input."""
import io
import json
from pathlib import Path
import subprocess
import sys
import numpy as np
from budget import stats
from feedback import load


def replay(trace):
    a = load(trace, 52482)
    armed = (a[:, 6] == 1) & (a[:, 7] == 1)
    old = armed & np.isfinite(a[:, 4:6]).all(1)
    if not np.allclose(a[old, 11:18], [9, .68, 1, 4, 1, 200, 0]):
        raise ValueError('expected rapid reference')
    active = old & (a[:, 4] >= -256) & (a[:, 4] < 256) & (a[:, 5] >= -180) & (a[:, 5] < 180)
    inputs = io.StringIO()
    np.savetxt(inputs, np.c_[active, armed, a[:, 1], np.where(a[:, 20]>0, a[:, 20], a[:, 2]),
                             a[:, 3], np.nan_to_num(a[:, 4:6]), a[:, 18:20]], fmt='%.12g')
    start = np.maximum.accumulate(np.where(active & ~np.r_[False, active[:-1]], a[:, 1], 0))
    masks = {'all': active, 'sustained': active & (a[:, 1]-start >= 150)}
    report = dict(trace=trace.name, old=int(old.sum()), kept=int(active.sum()), models={})
    for model in ('50 20 .5 50 20 .65', '54 12 .16 54 12 .13'):
        results = {}
        for mode in (9, 10):
            data = subprocess.check_output(['build/motion_replay.exe', '--closed', '1'], text=True,
                        input=f'{model} {mode} .68 4 1\n'+inputs.getvalue())
            result = np.loadtxt(io.StringIO(data))
            results[mode] = {k: stats(result, mask, active) for k, mask in masks.items() if mask.any()}
        report['models'][model] = results
    return report


if __name__ == '__main__':
    report = replay(Path(sys.argv[1]))
    Path('runs/sync.json').write_text(json.dumps(report, indent=2))
    print(report['old'], report['kept'])
    for model, results in report['models'].items():
        for mode, masks in results.items():
            for mask, v in masks.items():
                print(model, mode, mask, *(v[k] for k in ('n', 'mean', 'p95', 'within10', 'including_pauses', 'travel')))
