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


class PDController:
    def __init__(self, kp: float, kd: float, max_output: float, deadzone: float):
        self.kp, self.kd = kp, kd
        self.max_output, self.deadzone = max_output, deadzone
        self.previous_error: float | None = None

    def step(self, error: float, dt: float) -> float:
        dt = max(dt, 1e-3)
        if abs(error) <= self.deadzone:
            self.previous_error = error
            return 0.0
        derivative = 0.0 if self.previous_error is None else (error - self.previous_error) / dt
        self.previous_error = error
        return float(np.clip(self.kp * error + self.kd * derivative, -self.max_output, self.max_output))
