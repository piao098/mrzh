from __future__ import annotations

from dataclasses import dataclass
from typing import Iterable

import numpy as np


@dataclass(slots=True)
class Detection:
    x1: float
    y1: float
    x2: float
    y2: float
    confidence: float
    class_id: int

    @property
    def center(self) -> tuple[float, float]:
        return ((self.x1 + self.x2) * 0.5, (self.y1 + self.y2) * 0.5)


def iou(a: Detection, b: Detection) -> float:
    left, top = max(a.x1, b.x1), max(a.y1, b.y1)
    right, bottom = min(a.x2, b.x2), min(a.y2, b.y2)
    intersection = max(0.0, right - left) * max(0.0, bottom - top)
    area_a = max(0.0, a.x2 - a.x1) * max(0.0, a.y2 - a.y1)
    area_b = max(0.0, b.x2 - b.x1) * max(0.0, b.y2 - b.y1)
    union = area_a + area_b - intersection
    return intersection / union if union > 0 else 0.0


def nms(detections: Iterable[Detection], threshold: float) -> list[Detection]:
    remaining = sorted(detections, key=lambda item: item.confidence, reverse=True)
    kept: list[Detection] = []
    while remaining:
        best = remaining.pop(0)
        kept.append(best)
        remaining = [item for item in remaining if item.class_id != best.class_id or iou(best, item) <= threshold]
    return kept


def decode_yolov8(output: np.ndarray, source_shape: tuple[int, int], input_size: int, confidence: float, iou_threshold: float) -> list[Detection]:
    if output.ndim != 3 or output.shape[0] != 1 or output.shape[1] < 6:
        raise ValueError(f"unexpected model output shape: {output.shape}")
    height, width = source_shape
    scale_x, scale_y = width / input_size, height / input_size
    candidates: list[Detection] = []
    for row in output[0].T:
        scores = row[4:]
        class_id = int(np.argmax(scores))
        score = float(scores[class_id])
        if score < confidence:
            continue
        cx, cy, box_w, box_h = (float(value) for value in row[:4])
        candidates.append(Detection(
            max(0.0, (cx - box_w * 0.5) * scale_x),
            max(0.0, (cy - box_h * 0.5) * scale_y),
            min(float(width), (cx + box_w * 0.5) * scale_x),
            min(float(height), (cy + box_h * 0.5) * scale_y),
            score, class_id,
        ))
    return nms(candidates, iou_threshold)


def select_target(detections: Iterable[Detection], frame_center: tuple[float, float], preferred_class: int | None = 0) -> Detection | None:
    items = list(detections)
    preferred = [item for item in items if item.class_id == preferred_class]
    pool = preferred or items
    if not pool:
        return None
    cx, cy = frame_center
    return min(pool, key=lambda item: (item.center[0] - cx) ** 2 + (item.center[1] - cy) ** 2)


class KalmanTracker:
    def __init__(self, process_noise: float = 18.0, measurement_noise: float = 12.0):
        self.process_noise = process_noise
        self.measurement_noise = measurement_noise
        self.state = np.zeros(4, dtype=np.float64)
        self.covariance = np.eye(4, dtype=np.float64) * 100.0
        self.initialized = False

    def update(self, measurement: tuple[float, float], dt: float) -> tuple[float, float]:
        dt = float(np.clip(dt, 1e-3, 0.25))
        if not self.initialized:
            self.state[:2] = measurement
            self.initialized = True
            return measurement
        transition = np.array([[1, 0, dt, 0], [0, 1, 0, dt], [0, 0, 1, 0], [0, 0, 0, 1]], dtype=np.float64)
        self.state = transition @ self.state
        self.covariance = transition @ self.covariance @ transition.T + np.eye(4) * self.process_noise * dt
        observation = np.array([[1, 0, 0, 0], [0, 1, 0, 0]], dtype=np.float64)
        residual = np.asarray(measurement) - observation @ self.state
        innovation = observation @ self.covariance @ observation.T + np.eye(2) * self.measurement_noise
        gain = self.covariance @ observation.T @ np.linalg.inv(innovation)
        self.state += gain @ residual
        self.covariance = (np.eye(4) - gain @ observation) @ self.covariance
        return (float(self.state[0]), float(self.state[1]))


class AimmyPointerMotion:
    def __init__(self, sensitivity: float = 0.8, ema_enabled: bool = False, ema_smoothing: float = 0.5, path: str = "cubic_bezier", exponential_edge_boost: float = 8.0, exponential_min_speed: float = 2.0):
        self.sensitivity = float(np.clip(sensitivity, 0.01, 1.0))
        self.ema_enabled = ema_enabled
        self.ema_smoothing = float(np.clip(ema_smoothing, 0.01, 1.0))
        self.path = path if path in {"cubic_bezier", "exponential", "linear", "perlin_noise", "axis_exponential"} else "cubic_bezier"
        self.exponential_edge_boost = float(np.clip(exponential_edge_boost, 1.0, 100.0))
        self.exponential_min_speed = float(np.clip(exponential_min_speed, 0.0, 10.0))
        self._filtered = [0.0, 0.0]
        self._remainder = [0.0, 0.0]
        self._direction = [0, 0]
        self._has_previous = False

    def reset(self) -> None:
        self._filtered = [0.0, 0.0]
        self._remainder = [0.0, 0.0]
        self._direction = [0, 0]
        self._has_previous = False

    def step(self, target: tuple[float, float], observed: tuple[float, float], dt: float, jitter: tuple[int, int] = (0, 0)) -> tuple[int, int]:
        frames = float(np.clip(60.0 * max(0.0, dt), 0.0, 4.0)) if self._has_previous else 1.0
        self._has_previous = True
        progress = 1.0 - self.sensitivity
        factor = progress * progress * (3.0 - 2.0 * progress)
        if self.path == "linear":
            factor = progress
        elif self.path in {"exponential", "axis_exponential"}:
            factor = (progress + 0.2) ** 3
            command = (target[0] * factor, target[1] * factor)
        elif self.path == "perlin_noise":
            # Aimmy's noise path perturbs the perpendicular component while
            # retaining the same sensitivity-scaled base command.
            length = float(np.hypot(target[0], target[1]))
            if length > 0:
                perpendicular = (-target[1] / length, target[0] / length)
                noise_x = 20.0 * np.sin(progress * 0.5 * 12.9898)
                noise_y = 20.0 * np.sin((progress * 0.5 + 100.0) * 78.233)
                command = (target[0] * progress + perpendicular[0] * noise_x + noise_y * 0.3,
                           target[1] * progress + perpendicular[1] * noise_x + noise_y * 0.3)
            else:
                command = (target[0] * progress, target[1] * progress)
        else:
            command = (target[0] * factor, target[1] * factor)
        if self.path == "exponential":
            command = tuple(np.copysign(min(abs(error), self.exponential_min_speed), error) if abs(value) < min(abs(error), self.exponential_min_speed) else value for value, error in zip(command, target))
        smoothing = self.ema_smoothing if self.ema_enabled else 1.0
        output = []
        for axis in range(2):
            error = float(observed[axis])
            direction = int(np.sign(error))
            if abs(error) <= 0.5:
                self._filtered[axis] = self._remainder[axis] = 0.0
                self._direction[axis] = 0
                output.append(0)
                continue
            if direction != self._direction[axis]:
                self._filtered[axis] = self._remainder[axis] = 0.0
                self._direction[axis] = direction
            magnitude = abs(error)
            speed = float(np.clip(command[axis] * direction, 0.0, magnitude))
            if self._filtered[axis] == 0 or speed == 0 or smoothing >= 1:
                self._filtered[axis] = speed
            else:
                self._filtered[axis] += (1 - (1 - smoothing) ** frames) * (speed - self._filtered[axis])
            jitter_limit = int(abs(self._filtered[axis]) / 2)
            bounded_jitter = int(np.clip(jitter[axis], -jitter_limit, jitter_limit))
            adjusted = float(np.clip(self._filtered[axis] + direction * bounded_jitter, 0.0, magnitude))
            delta = adjusted if frames == 1 else magnitude * (1 - (1 - adjusted / magnitude) ** frames)
            desired = min(min(np.floor(magnitude + 0.5), max(1.0, 150.0 * frames)), delta + self._remainder[axis])
            step = int(desired)
            self._remainder[axis] = desired - step
            output.append(direction * step)
        if self.path in {"exponential", "axis_exponential"}:
            shared = float(np.hypot(*target)) if self.path == "exponential" else None
            for axis, value in enumerate(output):
                distance = abs(target[axis]) if shared is None else shared
                t = min(distance / 160.0, 1.0)
                multiplier = 1.0 + (self.exponential_edge_boost - 1.0) * t * t * (3.0 - 2.0 * t)
                # Match std::lround for both positive and negative half steps.
                magnitude = min(600, int(abs(value) * multiplier + 0.5))
                output[axis] = magnitude if value >= 0 else -magnitude
        return tuple(output)
