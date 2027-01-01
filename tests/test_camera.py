import unittest
import tempfile
import numpy as np
from python_test.camera import Session, fit


class CalibrationTest(unittest.TestCase):
    def test_scene_motion_with_fixed_foreground(self):
        rng = np.random.default_rng(17)
        with tempfile.TemporaryDirectory() as folder:
            session = Session(folder)
            for size in (1280, 960):
                frame = rng.integers(0, 256, (size, size, 4), dtype=np.uint8)
                y, x, side = size//5, 11*size//20, 2*size//5
                scene = rng.integers(0, 256, (side+18, side+18, 4), dtype=np.uint8)
                for k in range(2):
                    # Reuse the same native buffer; only the background moves.
                    top, left = 9-6*k, 9+12*k-6
                    frame[y:y+side, x:x+side] = scene[top:top+side, left:left+side]
                    session.sample(frame, size, size, k*8, k*8+1, 0, 0, 0, 0)
            self.assertFalse(any(session.finish()))
            rows = np.array(session.rows)
            np.testing.assert_allclose(rows[:, 6:8], [[0, 0], [12, -6], [12, -6], [24, -12]], atol=.35)
            self.assertTrue((rows[[1, 3], 8] >= .5).all())

    def test_separate_sources_and_reject_unobservable(self):
        rng = np.random.default_rng(7)
        t = np.arange(0, 15000, 8.)
        u = np.zeros((len(t), 4))
        u[:900, :2] = rng.integers(-6, 7, (900, 2))
        u[950:, 2:] = rng.integers(-6, 7, (len(t)-950, 2))
        u = u.cumsum(0)
        camera = rng.normal(0, .2, (len(t), 2))
        for i, (delay, gain) in enumerate([(44, .72), (44, .85), (56, .44), (56, .60)]):
            camera[:, i%2] += gain*np.mean([np.interp(t-delay+o, t+3, u[:, i])
                                            for o in (-8,-4,0,4,8)], axis=0)
        rows = np.column_stack([t, t+3, u, camera, np.ones(len(t))])
        actual = fit(rows)
        np.testing.assert_allclose(actual[:, :2], [[.72,.85],[.44,.60]], atol=.02)
        np.testing.assert_allclose(actual[:, 2:], [[44,20],[56,20]], atol=2)
        moving = np.column_stack([rows, np.where(t >= 7400, 8, 7)])
        filtered = fit(moving)
        np.testing.assert_allclose(filtered[0], actual[0])
        self.assertFalse(filtered[1].any())
        rows[:, 4:6] = rows[:, 2:4]  # indistinguishable inputs
        self.assertFalse(fit(rows).any())
