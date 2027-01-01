"""Compare brief gaps in detections, separately from association holds."""
import argparse
from collections import Counter
import csv
from pathlib import Path


def measure(folder, ring):
    totals = {key: Counter() for key in ('all', 'far', 'mid', 'near')}
    last = anchor = None
    missing = []
    with (folder/'frames.csv').open(newline='') as stream:
        rows = csv.reader(stream)
        header = next(rows)
        indexes = [header.index(k) for k in (
            'ready_ms', 'fresh', 'aim', 'armed', 'probe', 'detections',
            'red_x', 'blue_x', 'error_x', 'error_y', 'red_candidates',
            'outside_focus', 'reason', 'focus', 'focus_height', 'threshold1', 'threshold2')]
        for row in rows:
            if len(row) != len(header):
                continue
            (time, fresh, aim, armed, probe, hits, red, blue, x, y, candidates,
             outside, reason, width, height, rmin, bmin) = (row[i] for i in indexes)
            t = float(time)
            active = aim == '1' and armed == '1' and probe == '0'
            if not active or (last is not None and not 0 < t-last <= 50):
                last = anchor = None
                missing.clear()
            if not active or fresh != '1':
                continue
            if (width, height, float(rmin), float(bmin)) != ('512', '360', .79, .64):
                raise ValueError(f'Incompatible detection settings in {folder}')
            if last is not None and anchor and not missing:
                totals['all']['visible_ms'] += t-last
                previous_band = anchor[0]
                if previous_band:
                    totals[previous_band]['visible_ms'] += t-last
            last = t
            if not int(hits):
                if anchor:
                    missing.append((t, 'outside' if int(outside) else
                                    'unpaired' if int(candidates) else 'no_red'))
                continue
            totals['all']['detections'] += 1
            totals['all']['holds'] += reason == 'no_lock'
            gap = int(blue)-int(red) if red and blue else 0
            size = gap / (.9 if ring else 1.)
            band = None if not gap else 'far' if size < 240 else 'mid' if size < 440 else 'near'
            if missing and 50 <= t-missing[0][0] < 300:
                previous_band, prev_gap, px, py = anchor
                # Similar endpoints are a proxy, not a confirmed identity.
                similar = (gap and prev_gap and abs(gap-prev_gap) <= .1*prev_gap
                           and (float(x)-float(px))**2+(float(y)-float(py))**2 <= 80**2)
                for key in ('all', previous_band):
                    if key:
                        counter = totals[key]
                        counter['gaps'] += 1
                        counter['similar'] += int(bool(similar))
                        counter['missing_ms'] += t-missing[0][0]
                        counter.update(kind for _, kind in missing)
                        if similar:
                            counter.update('similar_'+kind for _, kind in missing)
            anchor = (band, gap, x, y)
            missing.clear()
    return totals


def report(label, groups):
    for band, c in groups.items():
        if not c['visible_ms']:
            continue
        rate = 10000/c['visible_ms']
        print(label, band, f"visible_s={c['visible_ms']/1000:.2f}",
              f"gaps={c['gaps']} per10s={c['gaps']*rate:.2f}",
              f"similar={c['similar']} per10s={c['similar']*rate:.2f}",
              f"missing_s={c['missing_ms']/1000:.2f}",
              f"no_red/unpaired/outside={c['no_red']}/{c['unpaired']}/{c['outside']}",
              f"similar_frames={c['similar_no_red']}/{c['similar_unpaired']}/{c['similar_outside']}",
              f"holds={c['holds']}/{c['detections']}" if band == 'all' else '')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ring', action='store_true', help='Use the 90 percent ring scale')
    parser.add_argument('folders', type=Path, nargs='+')
    args = parser.parse_args()
    combined = {}
    for folder in args.folders:
        counts = measure(folder, args.ring)
        report(folder.name, counts)
        for key, values in counts.items():
            combined.setdefault(key, Counter()).update(values)
    report('total', combined)
