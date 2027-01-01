"""Foreground-only, user-started camera calibration. No mouse output or image files."""
from pathlib import Path
from collections import deque
from concurrent.futures import ThreadPoolExecutor
import csv
import cv2 as cv
import numpy as np


def scene_region(width, height):
    """Right of the reticle, above the avatar; coordinates in the capture."""
    unit = min(width, height)
    side = round(.40 * unit)
    x = width // 2 + round(.05 * unit)
    y = height // 2 - round(.30 * unit)
    return x, y, side


def fit(rows):
    # Sample columns: image ms, input snapshot ms, hand XY, sent XY, screen XY, quality.
    data = np.asarray(rows, dtype=float)
    result = np.zeros((2, 4))
    if len(data) < 80:
        return result
    t, read = data[:, 0], data[:, 1]
    end = np.arange(len(t))
    start = np.maximum(0, np.searchsorted(t, t-32))
    invalid = np.cumsum(data[:, 8] < .5)
    valid = ((t-t[start] >= 18) & (t-t[start] <= 45) &
             (invalid[end] == invalid[start]) & (t > t[0]+180))
    if data.shape[1] > 9:
        # Only the dash key (Caps Lock) invalidates calibration windows.
        busy = np.cumsum((data[:, 9].astype(int) & 8) != 0)
        before = np.searchsorted(t, t[start]-400)
        valid &= busy[end] == np.r_[0, busy][before]
    # Exclude windows with activity from the other source, including its delay tail.
    left = np.maximum(0, np.searchsorted(read, t[start]-130)-1)
    right = np.maximum(0, np.searchsorted(read, t, side='right')-1)
    observed = data[:, 6:8]-data[start, 6:8]
    for source in range(2):
        counts = data[:, 2+2*source:4+2*source]
        other = data[:, 4-2*source:6-2*source]
        travel = np.cumsum(np.abs(np.diff(other, axis=0, prepend=other[:1])).sum(axis=1))
        clean = valid & (travel[right] == travel[left])
        # One confirmed send per probe slot. Reconstruct the step at send
        # time instead of spreading it between consecutive input snapshots.
        events = None
        if source == 1 and data.shape[1] > 10:
            changed = np.flatnonzero(np.any(np.diff(counts, axis=0), axis=1))+1
            if not len(changed):
                continue
            stamps = data[changed, 10]
            if np.any(stamps<=read[changed-1]) or np.any(stamps>read[changed]):
                continue
            events = (stamps, counts[np.r_[0,changed]])
        axes = []
        for axis in range(2):
            use = np.flatnonzero(clean & (np.abs(observed[:, axis]) >= 3))
            if len(use) < 48:
                continue
            train, test = np.split(use, [int(.65*len(use))])
            if t[train[-1]]-t[train[0]] < 400:
                continue
            y = observed[:, axis]
            if min((y[train]>0).sum(), (y[train]<0).sum()) < 6:
                continue
            # Uniform response over a short interval, sampled at five midpoints.
            grid = np.arange(-120, 25, 2)
            if events is None:
                curves = np.array([np.interp(t+offset, read, counts[:, axis]) for offset in grid])
            else:
                stamps, values = events
                curves = values[np.searchsorted(stamps, t[None,:]+grid[:,None], side='right'), axis]
            curves -= curves[:, start]
            candidates = []
            for delay in range(12, 97, 2):
                for width in (10, 20, 30, 40):
                    offsets = -delay + np.arange(-2, 3)*(width//5)
                    x = curves[(offsets-grid[0])//2].mean(axis=0)
                    good = train[np.abs(x[train]) >= 2]
                    if len(good) < .6*len(train):
                        continue
                    gain = np.median(y[good]/x[good])
                    if not .03 <= gain <= 5:
                        continue
                    loss = np.minimum(np.abs(y-gain*x), 40)
                    candidates.append((loss[train].mean(), delay, width, gain, loss[test].mean()))
            if not candidates:
                continue
            _, delay, width, gain, held = min(candidates)
            if held < .45*np.minimum(np.abs(y[test]), 40).mean():
                axes.append((axis, delay, width, gain, test))
        if axes and (len(axes)==1 or abs(axes[0][1]-axes[1][1]) <= 16):
            delay, width = np.median([a[1:3] for a in axes], axis=0)
            if events is not None:
                if len(axes) != 2:
                    continue
                # Validate the actual shared response used by the controller.
                for axis, _, _, gain, test in axes:
                    times = t[:,None]-delay+np.arange(-2,3)*width/5
                    pred = values[np.searchsorted(stamps, times, side='right'),axis].mean(axis=1)
                    residual = observed[test,axis]-gain*(pred[test]-pred[start[test]])
                    if np.abs(residual).mean() >= .45*np.abs(observed[test,axis]).mean():
                        break
                else:
                    result[source] = [axes[0][3], axes[1][3], delay, width]
                continue
            for axis, _, _, gain, _ in axes:
                result[source, axis] = gain
            result[source, 2:] = delay, width
    return result


class Session:
    sample_size = 256

    def __init__(self, folder):
        self.folder = Path(folder)
        self.rows = []
        self.previous = None
        self.region = None
        self.screen = np.zeros(2)
        self.window = cv.createHanningWindow((self.sample_size, self.sample_size), cv.CV_32F)
        # One worker preserves the order of adjacent frames. The native BGRA
        # buffer is borrowed for sample() only; never enqueue a view of it.
        self.worker = ThreadPoolExecutor(max_workers=1, thread_name_prefix='camera')
        self.pending = deque()
        self.backpressure = 0

    def _collect(self):
        job, row, side = self.pending.popleft()
        quality = 0.
        if job is not None:
            shift, quality = job.result()
            if np.isfinite(shift).all() and np.isfinite(quality) and max(map(abs, shift)) < 42:
                self.screen -= np.array(shift) * (side / self.sample_size)
            else:
                quality = 0.
        row[6:9] = [*self.screen, quality]
        self.rows.append(row)

    def close(self):
        self.worker.shutdown(wait=True, cancel_futures=True)
        self.pending.clear()

    def sample(self, pixels, width, height, ready, read, hx, hy, ax, ay, motion=0, sent=0, presented=-1):
        frame = np.frombuffer(pixels, np.uint8).reshape(height, width, 4)
        region = scene_region(width, height)
        if region != self.region:
            self.previous = None
            self.region = region
        x, y, side = region
        small = cv.resize(frame[y:y+side, x:x+side], (self.sample_size, self.sample_size),
                          interpolation=cv.INTER_AREA)
        gray = cv.cvtColor(small, cv.COLOR_BGRA2GRAY).astype(np.float32)
        while self.pending and (self.pending[0][0] is None or self.pending[0][0].done()):
            self._collect()
        # Bound memory and never silently drop a send or reorder timestamps.
        if len(self.pending) >= 8:
            self.backpressure += 1
            self._collect()
        job = None if self.previous is None else self.worker.submit(
            cv.phaseCorrelate, self.previous, gray.copy(), self.window)
        row = [ready, read, hx, hy, ax, ay, 0., 0., 0., motion, sent, presented,
               x, y, side, self.sample_size]
        self.pending.append((job, row, side))
        self.previous = gray

    def finish(self):
        try:
            while self.pending:
                self._collect()
        finally:
            self.close()
        path = self.folder / f'calibration-{int(self.rows[0][0])}.csv'
        with path.open('w', newline='') as file:
            writer = csv.writer(file)
            writer.writerow('ready_ms,read_ms,hand_x,hand_y,auto_x,auto_y,scene_x,scene_y,quality,motion,sent_ms,present_ms,roi_x,roi_y,roi_side,sample_side'.split(','))
            writer.writerows(self.rows)
        return tuple(map(float, fit(self.rows).ravel()))
