import unittest

import numpy as np

from python_test.core import AimmyPointerMotion, Detection, KalmanTracker, decode_yolov8, nms, select_target


class CoreTests(unittest.TestCase):
    def test_axis_motion_rejects_reversals_but_accumulates_persistent_error(self):
        for fps in (30, 60):
            for horizontal in (True, False):
                split = AimmyPointerMotion(path="axis_exponential", ema_enabled=True, exponential_edge_boost=9.9)
                legacy = AimmyPointerMotion(path="exponential", ema_enabled=True, exponential_edge_boost=9.9)
                for n in range(60):
                    noise = 2 if n % 2 else -2
                    point = (160, noise) if horizontal else (noise, 160)
                    major, minor = (0, 1) if horizontal else (1, 0)
                    step = split.step(point, point, 1 / fps)
                    original = legacy.step(point, point, 1 / fps)
                    self.assertEqual(step[minor], 0)
                    self.assertEqual(abs(original[minor]), 20)
                    self.assertEqual(step[major], original[major])
                split.reset()
                moves = [split.step((2, 0), (2, 0), 1 / fps)[0] for _ in range(20)]
                self.assertEqual(moves[0], 0)
                self.assertGreater(sum(moves), 0)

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

    def test_kalman_and_aimmy_motion_are_bounded(self):
        tracker = KalmanTracker()
        controller = AimmyPointerMotion()
        tracker.update((100, 100), 0.016)
        point = tracker.update((102, 101), 0.016)
        output = controller.step((point[0] - 50, point[1] - 50), (point[0] - 50, point[1] - 50), 0.016)
        self.assertTrue(np.isfinite(point).all())
        self.assertTrue(all(0 <= value <= 150 for value in output))

    def test_exponential_path_is_fast_at_edge_and_keeps_near_speed(self):
        controller = AimmyPointerMotion(path="exponential")
        near = controller.step((10, 0), (10, 0), 0.016)
        controller.reset()
        edge = controller.step((160, 0), (160, 0), 0.016)
        self.assertGreaterEqual(near[0], 2)
        self.assertGreaterEqual(edge[0], 60)
        extreme = AimmyPointerMotion(path="exponential", exponential_edge_boost=100).step((160, 0), (160, 0), 0.016)
        self.assertGreaterEqual(extreme[0], 500)
        self.assertLessEqual(extreme[0], 600)


if __name__ == "__main__":
    unittest.main()
