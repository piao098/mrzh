"""Compare frame-age correction on archived game traces, without any input devices."""
from pathlib import Path
import json
import numpy as np
from quality import load, replay, score

WEIGHTS = (0, .25, .5, .75, 1)
AUTO = [.267821, .360911, 32, 30]
HAND = [.408236, .336678, 22, 10]


def probe(folder):
    z = np.loadtxt(folder/'calibration-34532840.csv', delimiter=',', skiprows=1)
    ready, age = np.loadtxt(folder/'frames.csv', delimiter=',', skiprows=1, usecols=(4,6)).T
    counts = z[:,4:6]
    steps = np.diff(counts, axis=0)
    changed = np.flatnonzero(np.any(steps, axis=1))
    sent = z[changed+1,10]
    moves = np.genfromtxt(folder/'moves.csv', delimiter=',', names=True, dtype=None, encoding='utf8')
    live = moves[moves['status']=='sent'][:len(sent)]
    np.testing.assert_array_equal(steps[changed], np.c_[live['sent_x'],live['sent_y']])
    t = z[:,0] - np.median(sent-live['send_ms'])
    idx = np.searchsorted(ready,t-.05)
    np.testing.assert_allclose(t,ready[idx],rtol=0,atol=.05)
    age = age[idx]
    base = float(np.median(age[age>=0]))
    report = dict(sends=len(sent), valid=int((age>=0).sum()), median_ms=base, weights={})
    bad = np.cumsum(z[:,8]<.5)
    # Linear retirement in SentMotion, not the 5-point calibration approximation.
    for w in WEIGHTS:
        shift = np.where(age>=0, np.clip(w*(age-round(base)), -6, 6), 0)
        effect = np.clip(.5+(z[:,0,None]-shift[:,None]-sent-AUTO[2])/AUTO[3], 0, 1)
        residual = effect @ steps[changed]*AUTO[:2]-z[:,6:8]
        windows = {}
        for span in (15,32,60):
            left = np.searchsorted(t,t-span)
            use = (t>t[0]+180)&(bad==bad[left])&(t-t[left]>=span/2)
            e = np.linalg.norm(residual-residual[left],axis=1)
            train = e[use & (t<t[0]+19500)]
            test = e[use & (t>t[0]+19700)]
            windows[span] = dict(n=len(test), train=float(train.mean()), mean=float(test.mean()), p95=float(np.percentile(test,95)))
        report['weights'][w] = windows
    return report


def main():
    root = Path('runs/trace')
    report = dict(probe=probe(next(root.glob('2027-01-01-01-52-*'))), sessions={})
    for stamp in ('01-30','01-52','02-18'):
        folder = next(root.glob('2027-01-01-'+stamp+'-*'))
        rows = load(folder,67255 if stamp=='02-18' else None,ages=True)
        runs = {}
        for scene in (0,1):
            runs[scene] = {}
            for w,clock in [(w,k) for w in WEIGHTS for k in (0,1,2)]:
                result = replay(rows,'build/tracking.exe',HAND,AUTO,AUTO,retime=stamp=='01-30',timing=(w,scene,clock))
                runs[scene][f"{w}-{clock}"] = score(rows,result)
        report['sessions'][stamp] = dict(n=len(rows), trials=runs)
    print(json.dumps(report,indent=2))


if __name__=='__main__':
    main()
