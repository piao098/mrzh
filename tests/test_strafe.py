import tempfile
import unittest
from pathlib import Path

import cv2 as cv
import numpy as np

from scripts.strafe import analyse, shifts


class StrafeTest(unittest.TestCase):
    def test_delay_versus_gradual_response(self):
        rng = np.random.default_rng(147)
        # A synthetic camera with a 36 ms input delay, integrated at 1 kHz.
        signal = np.repeat([0, -1, 1, 0, 1, -1]*8, rng.integers(180, 380, 48))
        keys = np.c_[np.arange(len(signal)), signal<0, signal>0, np.ones(len(signal))]
        stamps = np.cumsum(rng.integers(7, 17, len(signal)//6))
        stamps = stamps[stamps<len(signal)]
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            np.savetxt(folder/'keys.csv', keys, delimiter=',', header='ms,a,d,poll_ms')
            for tau in (0, 32):
                speed = 0.
                path = []
                for value in np.r_[np.zeros(36), signal]:
                    speed += (value-speed)/(tau or 1)
                    path.append(speed*.4)
                dx = np.diff(np.cumsum(path)[stamps], prepend=0)+rng.normal(0,.06,len(stamps))
                scene = np.c_[stamps, stamps+6, stamps*0+1, dx, stamps*0, stamps*0+4]
                np.savetxt(folder/'scene.csv', scene, delimiter=',', header='present,ready,n,dx,dy,tiles')
                report = analyse(folder)
                fit = report['gradual' if tau else 'immediate']
                self.assertLessEqual(abs(fit['delay_ms']-36), 3)
                self.assertEqual(fit['tau_ms'], tau)
                self.assertEqual(report['test_error_reduction_pct']>10, bool(tau))
                self.assertGreater(report['responses']['reverse']['n'], 5)

    def test_wall_shift_ignores_middle(self):
        wall = np.random.default_rng(7).integers(0,255,(480,960),dtype=np.uint8)
        moved = np.roll(wall,-6,axis=1)
        moved[:,250:700] = 0
        dx, _, n, *_ = shifts(wall, moved, cv.createHanningWindow((192,144),cv.CV_32F))
        self.assertEqual(n,4)
        self.assertAlmostEqual(dx,6,delta=.25)
