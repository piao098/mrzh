"""Run the real probe schedule against a synthetic camera. No window/input APIs."""
import io
from pathlib import Path
import subprocess
import sys
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from python_test.camera import fit


def main():
    text = subprocess.check_output(['build/sync_replay.exe', '--probe'], text=True)
    t, read, x, y, sent = np.loadtxt(io.StringIO(text)).T
    counts = np.column_stack([x, y])
    changes = np.diff(counts, axis=0, prepend=counts[:1])
    moving = (changes != 0).any(axis=1)
    assert abs(changes).max() <= 24 and abs(counts).max() <= 48
    assert not (changes[:, 0]*changes[:, 1]).any() and not counts[-1].any()
    for scale, delay, width in [([.408,.298],30,25), ([.50,.65],50,20), ([.36,.60],43,10)]:
        # Continuous response + measurement noise, independent of the fit's grid.
        effect = np.clip(.5+(t[:,None]-sent[moving]-delay)/width, 0, 1)
        scene = effect @ changes[moving]*scale
        scene += np.random.default_rng(13).normal(0,.26,scene.shape)
        rows = np.column_stack([t, read, t*0, t*0, counts, scene, np.ones(len(t)), t*0, sent])
        result = fit(rows)
        assert not result[0].any()
        np.testing.assert_allclose(result[1,:2], scale, atol=.015)
        assert abs(result[1,2]-delay)<=2 and abs(result[1,3]-width)<=6
        print('probe', scale, delay, width, '->', result[1].round(4))
    rows[:,7] = 0  # unobservable Y must reject the whole program response
    assert not fit(rows)[1].any()


if __name__ == '__main__':
    main()
