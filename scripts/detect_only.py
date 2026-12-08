"""Resume missing detector JSON files without loading or running SAM2."""
from __future__ import annotations

import argparse
import csv
import json
import os
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dataset", type=Path, required=True,
                        help="Video directory containing crops/ and labels/")
    parser.add_argument("--gpu-runtime", type=Path, help="Optional isolated PyTorch GPU packages")
    parser.add_argument("--device", choices=("cpu", "cuda"), default="cpu")
    parser.add_argument("--limit", type=int, default=0)
    args = parser.parse_args()
    if args.gpu_runtime:
        sys.path.insert(0, str(args.gpu_runtime.resolve()))
    extra = Path(os.environ.get("MRZH_TEACHER_DEPS", r"G:\codex_temp\mrzh_transformers"))
    if extra.exists():
        sys.path.insert(0, str(extra))
    sys.path.insert(0, str(ROOT))
    import cv2
    import numpy as np
    import onnxruntime as ort
    import torch
    from PIL import Image
    from torchvision.ops import nms
    from transformers import AutoModelForZeroShotObjectDetection, AutoProcessor
    from python_test.core import decode_yolov8

    directory = args.dataset.resolve()
    labels = directory / "labels"
    with (directory / "crops/candidates.csv").open(encoding="utf-8-sig", newline="") as stream:
        rows = list(csv.DictReader(stream))
    pending = []
    for row in rows:
        stem = Path(row["crop"]).stem
        missing = [key for key in ("person", "game", "legacy")
                   if not (labels / key / f"{stem}.json").is_file()]
        if missing:
            pending.append((row, stem, missing))
    if args.limit:
        pending = pending[:args.limit]
    print(f"missing_frames={len(pending)} device={args.device} SAM2=disabled", flush=True)
    if not pending:
        return
    torch.set_num_threads(4)
    if args.device == "cuda" and not torch.cuda.is_available():
        parser.error("CUDA requested but unavailable")
    processor = AutoProcessor.from_pretrained(ROOT / "models/teacher/gdino_t", local_files_only=True)
    model = AutoModelForZeroShotObjectDetection.from_pretrained(
        ROOT / "models/teacher/gdino_t", local_files_only=True).eval().to(args.device)
    options = ort.SessionOptions()
    options.intra_op_num_threads = 2
    options.inter_op_num_threads = 1
    legacy = ort.InferenceSession(str(ROOT / "models/mrzh-fix.onnx"),
                                 sess_options=options, providers=["CPUExecutionProvider"])
    prompts = {"person": "person.", "game": "game character."}
    started = time.monotonic()
    high_boxes = 0
    for count, (row, stem, missing) in enumerate(pending, 1):
        image_path = directory / "crops/crops" / f"{stem}.png"
        with Image.open(image_path) as original:
            image = original.convert("RGB")
        for key in missing:
            destination = labels / key / f"{stem}.json"
            # Another authorized worker may have completed this frame while loading.
            if destination.exists():
                continue
            objects = []
            if key in prompts:
                inputs = processor(images=image, text=prompts[key], return_tensors="pt").to(args.device)
                with torch.inference_mode():
                    output = model(**inputs)
                result = processor.post_process_grounded_object_detection(
                    output, inputs.input_ids, threshold=.4, text_threshold=.3,
                    target_sizes=[(image.height, image.width)])[0]
                boxes, scores = result["boxes"].detach().cpu(), result["scores"].detach().cpu()
                boxes[:, 0::2].clamp_(0, image.width)
                boxes[:, 1::2].clamp_(0, image.height)
                indices = torch.where((boxes[:, 2] > boxes[:, 0]) & (boxes[:, 3] > boxes[:, 1]))[0]
                if len(indices):
                    indices = indices[nms(boxes[indices], scores[indices], .5)]
                objects = [{"dino_box": boxes[i].tolist(), "dino_score": float(scores[i]),
                            "phrase": result["text_labels"][i], "source": prompts[key]}
                           for i in indices]
            else:
                resized = cv2.resize(np.asarray(image), (320, 320), interpolation=cv2.INTER_LINEAR)
                tensor = np.ascontiguousarray(resized.transpose(2, 0, 1)[None], dtype=np.float32) / 255
                output = legacy.run([legacy.get_outputs()[0].name],
                                    {legacy.get_inputs()[0].name: tensor})[0]
                objects = [{"dino_box": [o.x1, o.y1, o.x2, o.y2], "dino_score": o.confidence,
                            "phrase": "head" if o.class_id == 0 else "body", "source": "legacy",
                            "legacy_class": o.class_id}
                           for o in decode_yolov8(output, (image.height, image.width), 320, .4, .45)]
            record = {"image": f"../crops/crops/{stem}.png", "size": [image.width, image.height],
                      "timestamp_s": float(row["timestamp_s"]),
                      "prompt": prompts.get(key, "mrzh-fix.onnx"), "objects": objects,
                      "inference_device": args.device, "sam2_used": False}
            destination.parent.mkdir(parents=True, exist_ok=True)
            temporary = destination.with_suffix(f".json.{os.getpid()}.tmp")
            temporary.write_text(json.dumps(record, ensure_ascii=False), encoding="utf-8")
            os.replace(temporary, destination)
            high_boxes += sum(float(obj["dino_score"]) > .87 for obj in objects)
        if count % 20 == 0 or count == len(pending):
            print(f"processed={count}/{len(pending)} elapsed_s={time.monotonic()-started:.1f} "
                  f"new_boxes_above_087={high_boxes}", flush=True)


if __name__ == "__main__":
    main()
