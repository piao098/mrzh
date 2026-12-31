import unittest
import numpy as np
from python_test.camera import fit


class CalibrationTest(unittest.TestCase):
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
        moving = np.column_stack([rows, np.where(t >= 7400, 4, 3)])
        filtered = fit(moving)
        np.testing.assert_allclose(filtered[0], actual[0])
        self.assertFalse(filtered[1].any())
        rows[:, 4:6] = rows[:, 2:4]  # indistinguishable inputs
        self.assertFalse(fit(rows).any())
