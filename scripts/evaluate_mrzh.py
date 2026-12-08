"""Compare body AP50 on human held-out frames and empty-label negatives."""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

import cv2
import numpy as np
import onnxruntime as ort

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from python_test.core import decode_yolov8


def iou(a, b):
    x1, y1 = max(a[0], b[0]), max(a[1], b[1])
    x2, y2 = min(a[2], b[2]), min(a[3], b[3])
    intersection = max(0, x2-x1) * max(0, y2-y1)
    area_a = max(0, a[2]-a[0]) * max(0, a[3]-a[1])
    area_b = max(0, b[2]-b[0]) * max(0, b[3]-b[1])
    return intersection / max(area_a + area_b - intersection, 1e-9)


def assess(model, data):
    session = ort.InferenceSession(str(model), providers=["CUDAExecutionProvider", "CPUExecutionProvider"])
    shape = session.get_outputs()[0].shape
    if shape != [1, 6, 2100]:
        raise ValueError(f"Unexpected output shape: {shape}")
    input_name = session.get_inputs()[0].name
    output_name = session.get_outputs()[0].name
    entries = []
    n_gt = 0
    negative_hits = 0
    negative_images = 0
    for image_path in sorted((data / "images/val").glob("*.png")):
        image = cv2.imread(str(image_path))
        rgb = cv2.cvtColor(cv2.resize(image, (320,320)), cv2.COLOR_BGR2RGB)
        tensor = np.ascontiguousarray(rgb.transpose(2,0,1)[None], dtype=np.float32) / 255
        raw = session.run([output_name], {input_name:tensor})[0]
        detections = decode_yolov8(raw, image.shape[:2], 320, .05, .45)
        boxes = []
        for line in (data / "labels/val" / (image_path.stem + ".txt")).read_text().splitlines():
            numbers = list(map(float, line.split()))
            if int(numbers[0]) != 1:
                continue
            _, cx, cy, w, h = numbers
            boxes.append([(cx-w/2)*640, (cy-h/2)*640, (cx+w/2)*640, (cy+h/2)*640])
        n_gt += len(boxes)
        matched = set()
        body = sorted((d for d in detections if d.class_id == 1), key=lambda d: -d.confidence)
        for d in body:
            prediction = (d.x1,d.y1,d.x2,d.y2)
            best = max((j for j in range(len(boxes)) if j not in matched),
                       key=lambda j: iou(prediction, boxes[j]), default=None)
            hit = best is not None and iou(prediction, boxes[best]) >= .5
            if hit:
                matched.add(best)
            entries.append((d.confidence, int(hit)))
        if not boxes and any(d.confidence >= .5 for d in body):
            negative_hits += 1
        if not boxes:
            negative_images += 1
    entries.sort(reverse=True)
    tp = 0
    ap = 0.0
    previous_recall = 0.0
    for rank, (score, hit) in enumerate(entries, 1):
        tp += hit
        recall = tp / n_gt
        if hit:
            ap += (recall - previous_recall) * tp / rank
            previous_recall = recall
    selected = [hit for score, hit in entries if score >= .5]
    return {"model": str(model), "output_shape": shape, "human_body_boxes": n_gt,
            "body_ap50_approx": round(ap,4), "body_precision_at_0.5": round(sum(selected)/len(selected),4) if selected else 0,
            "body_recall_at_0.5": round(sum(selected)/n_gt,4),
            "negative_images_with_body_at_0.5": negative_hits,
            "negative_images": negative_images}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--data", type=Path, required=True)
    parser.add_argument("--baseline", type=Path, required=True)
    parser.add_argument("--candidate", type=Path, required=True)
    args = parser.parse_args()
    print(json.dumps({"baseline":assess(args.baseline,args.data),
                      "candidate":assess(args.candidate,args.data)}, indent=2))


if __name__ == "__main__":
    main()
