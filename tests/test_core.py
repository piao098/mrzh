import unittest

import numpy as np

from python_test.core import Detection, KalmanTracker, PDController, decode_yolov8, nms, select_target


class CoreTests(unittest.TestCase):
    def test_decode_and_nms(self):
        output = np.zeros((1, 6, 2100), dtype=np.float32)
        output[0, :4, 0], output[0, 4, 0] = [160, 160, 40, 60], 0.9
        output[0, :4, 1], output[0, 4, 1] = [161, 161, 40, 60], 0.8
        detections = decode_yolov8(output, (640, 640), 320, 0.5, 0.45)
        self.assertEqual(len(detections), 1)
        self.assertAlmostEqual(detections[0].center[0], 320, delta=1)

    def test_class_aware_nms(self):
        a = Detection(0, 0, 10, 10, 0.9, 0)
        b = Detection(0, 0, 10, 10, 0.8, 1)
        self.assertEqual(len(nms([a, b], 0.1)), 2)

    def test_target_prefers_head(self):
        head = Detection(100, 100, 120, 120, 0.7, 0)
        body = Detection(48, 48, 52, 52, 0.9, 1)
        self.assertIs(select_target([body, head], (50, 50), 0), head)

    def test_kalman_and_pd_are_bounded(self):
        tracker = KalmanTracker()
        controller = PDController(0.3, 0.1, 20.0, 1.0)
        tracker.update((100, 100), 0.016)
        point = tracker.update((102, 101), 0.016)
        output = controller.step(point[0] - 50, 0.016)
        self.assertTrue(np.isfinite(point).all())
        self.assertLessEqual(abs(output), 20.0)


if __name__ == "__main__":
    unittest.main()
