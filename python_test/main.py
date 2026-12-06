from __future__ import annotations

import argparse
import configparser
import json
import time
from pathlib import Path

import cv2
import numpy as np

from .core import KalmanTracker, PDController, select_target
from .detector import Detector

ROOT = Path(__file__).resolve().parents[1]
LABELS = {0: "head", 1: "body"}


def load_config(path: Path) -> configparser.ConfigParser:
    config = configparser.ConfigParser()
    if not config.read(path, encoding="utf-8"):
        raise FileNotFoundError(path)
    return config


def draw(frame, detections, target, predicted, control):
    result = frame.copy()
    for item in detections:
        color = (0, 220, 0) if item.class_id == 0 else (255, 170, 0)
        cv2.rectangle(result, (int(item.x1), int(item.y1)), (int(item.x2), int(item.y2)), color, 2)
        cv2.putText(result, f"{LABELS.get(item.class_id)} {item.confidence:.2f}", (int(item.x1), max(18, int(item.y1) - 5)), cv2.FONT_HERSHEY_SIMPLEX, 0.5, color, 1)
    if target is not None:
        cv2.circle(result, tuple(map(int, target.center)), 6, (0, 0, 255), 2)
    if predicted is not None:
        cv2.circle(result, tuple(map(int, predicted)), 5, (255, 0, 255), 2)
    cv2.putText(result, f"PD sim: {control[0]:.1f}, {control[1]:.1f}", (10, 24), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (255, 255, 255), 2)
    return result


def process_frame(frame, detector, tracker, controller_x, controller_y, previous_time):
    now = time.perf_counter()
    dt = max(now - previous_time, 1e-3)
    detections, inference_ms = detector.infer(frame)
    center = (frame.shape[1] * 0.5, frame.shape[0] * 0.5)
    target = select_target(detections, center, 0)
    predicted, control = None, (0.0, 0.0)
    if target is not None:
        predicted = tracker.update(target.center, dt)
        control = (controller_x.step(predicted[0] - center[0], dt), controller_y.step(predicted[1] - center[1], dt))
    return detections, target, predicted, control, inference_ms, now


def main() -> int:
    parser = argparse.ArgumentParser(description="MRZH Python inference reference")
    parser.add_argument("--config", default=str(ROOT / "configs" / "default.ini"))
    parser.add_argument("--source", default="screen", help="screen, image path, or video path")
    parser.add_argument("--frames", type=int, default=0)
    parser.add_argument("--headless", action="store_true")
    parser.add_argument("--output", default="")
    args = parser.parse_args()
    config = load_config(Path(args.config))
    detector = Detector(ROOT / config.get("model", "path"), config.getint("model", "input_size"), config.getfloat("model", "confidence"), config.getfloat("model", "iou"))
    tracker = KalmanTracker(config.getfloat("tracking", "process_noise"), config.getfloat("tracking", "measurement_noise"))
    max_output, deadzone = config.getfloat("control", "max_output"), config.getfloat("control", "deadzone")
    controller_x = PDController(config.getfloat("control", "kp_x"), config.getfloat("control", "kd_x"), max_output, deadzone)
    controller_y = PDController(config.getfloat("control", "kp_y"), config.getfloat("control", "kd_y"), max_output, deadzone)
    print(json.dumps({"provider": detector.provider, "output_enabled": False}))
    count, previous_time, writer = 0, time.perf_counter(), None

    if args.source.lower() == "screen":
        from mss import MSS
        width, height = config.getint("capture", "width"), config.getint("capture", "height")
        with MSS() as grabber:
            monitor = grabber.monitors[1]
            region = {"left": monitor["left"] + (monitor["width"] - width) // 2, "top": monitor["top"] + (monitor["height"] - height) // 2, "width": width, "height": height}
            while args.frames <= 0 or count < args.frames:
                frame = np.asarray(grabber.grab(region), dtype=np.uint8)[:, :, :3]
                detections, target, predicted, control, inference_ms, previous_time = process_frame(frame, detector, tracker, controller_x, controller_y, previous_time)
                count += 1
                if count == 1 or count % 30 == 0:
                    print(json.dumps({"frame": count, "detections": len(detections), "inference_ms": round(inference_ms, 2), "control": [round(x, 2) for x in control]}))
                if not args.headless:
                    cv2.imshow("MRZH Python preview", draw(frame, detections, target, predicted, control))
                    if cv2.waitKey(1) & 0xFF == 27:
                        break
    else:
        source = Path(args.source)
        image = cv2.imread(str(source))
        if image is not None:
            detections, target, predicted, control, inference_ms, _ = process_frame(image, detector, tracker, controller_x, controller_y, previous_time)
            output = Path(args.output) if args.output else ROOT / "runs" / "result.jpg"
            output.parent.mkdir(parents=True, exist_ok=True)
            cv2.imwrite(str(output), draw(image, detections, target, predicted, control))
            print(json.dumps({"detections": len(detections), "inference_ms": round(inference_ms, 2), "output": str(output)}))
        else:
            capture = cv2.VideoCapture(str(source))
            if not capture.isOpened():
                raise RuntimeError(f"cannot open source: {source}")
            while capture.isOpened() and (args.frames <= 0 or count < args.frames):
                ok, frame = capture.read()
                if not ok:
                    break
                detections, target, predicted, control, _, previous_time = process_frame(frame, detector, tracker, controller_x, controller_y, previous_time)
                annotated = draw(frame, detections, target, predicted, control)
                if writer is None and args.output:
                    writer = cv2.VideoWriter(args.output, cv2.VideoWriter_fourcc(*"mp4v"), capture.get(cv2.CAP_PROP_FPS) or 30.0, (frame.shape[1], frame.shape[0]))
                if writer is not None:
                    writer.write(annotated)
                count += 1
                if not args.headless:
                    cv2.imshow("MRZH Python preview", annotated)
                    if cv2.waitKey(1) & 0xFF == 27:
                        break
            capture.release()
    if writer is not None:
        writer.release()
    cv2.destroyAllWindows()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
