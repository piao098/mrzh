from __future__ import annotations

import os
import sys
import time
from pathlib import Path

import cv2
import numpy as np

_DLL_HANDLES = []
if sys.platform == "win32":
    site_packages = Path(sys.prefix) / "Lib" / "site-packages"
    for candidate in (site_packages / "nvidia" / "cudnn" / "bin", site_packages / "nvidia" / "cu13" / "bin" / "x86_64"):
        if candidate.exists():
            _DLL_HANDLES.append(os.add_dll_directory(str(candidate)))
            os.environ["PATH"] = str(candidate) + os.pathsep + os.environ.get("PATH", "")

import onnxruntime as ort

from .core import Detection, decode_yolov8


class Detector:
    def __init__(self, model_path: str | Path, input_size: int = 320, confidence: float = 0.45, iou: float = 0.45):
        self.model_path, self.input_size = str(model_path), input_size
        self.confidence, self.iou = confidence, iou
        available = ort.get_available_providers()
        providers = ["CUDAExecutionProvider", "CPUExecutionProvider"] if "CUDAExecutionProvider" in available else ["CPUExecutionProvider"]
        self.session = ort.InferenceSession(self.model_path, providers=providers)
        self.provider = self.session.get_providers()[0]
        self.input_name = self.session.get_inputs()[0].name
        self.output_name = self.session.get_outputs()[0].name
        if self.session.get_inputs()[0].shape != [1, 3, input_size, input_size]:
            raise ValueError(f"unexpected model input: {self.session.get_inputs()[0].shape}")
        if self.session.get_outputs()[0].shape != [1, 6, 2100]:
            raise ValueError(f"unexpected model output: {self.session.get_outputs()[0].shape}")
        try:
            self.session.run([self.output_name], {self.input_name: np.zeros((1, 3, input_size, input_size), dtype=np.float32)})
        except Exception:
            if self.provider != "CUDAExecutionProvider":
                raise
            self.session = ort.InferenceSession(self.model_path, providers=["CPUExecutionProvider"])
            self.provider = "CPUExecutionProvider (CUDA warmup failed)"

    def infer(self, frame_bgr: np.ndarray) -> tuple[list[Detection], float]:
        resized = cv2.resize(frame_bgr, (self.input_size, self.input_size), interpolation=cv2.INTER_LINEAR)
        rgb = cv2.cvtColor(resized, cv2.COLOR_BGR2RGB)
        tensor = np.ascontiguousarray(rgb.transpose(2, 0, 1)[None], dtype=np.float32) / 255.0
        started = time.perf_counter()
        output = self.session.run([self.output_name], {self.input_name: tensor})[0]
        elapsed_ms = (time.perf_counter() - started) * 1000.0
        return decode_yolov8(output, frame_bgr.shape[:2], self.input_size, self.confidence, self.iou), elapsed_ms
