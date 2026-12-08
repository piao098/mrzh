"""Build a two-class training set from tracked bodies and conservative head candidates."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path

import cv2

from local_track import Detector


def line(class_id, box):
    x1, y1, x2, y2 = box
    return f"{class_id} {(x1+x2)/1280:.6f} {(y1+y2)/1280:.6f} {(x2-x1)/640:.6f} {(y2-y1)/640:.6f}"


def valid_head(head, body):
    h = head["box"]
    b = body["box"]
    hw, hh = h[2]-h[0], h[3]-h[1]
    bw, bh = b[2]-b[0], b[3]-b[1]
    cx, cy = (h[0]+h[2])/2, (h[1]+h[3])/2
    return (b[0] <= cx <= b[2] and b[1] <= cy <= b[1]+.60*bh
            and .08 <= hw/bw <= .70 and .05 <= hh/bh <= .50)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--review", type=Path, required=True)
    parser.add_argument("--negative", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--head-threshold", type=float, default=.80)
    args = parser.parse_args()
    source = args.review.resolve()
    destination = args.output.resolve()
    if destination.exists():
        parser.error("Output already exists")
    frames = json.loads((source / "tracks.json").read_text(encoding="utf-8"))["frames"]
    original = json.loads((source / "seed_review.json").read_text(encoding="utf-8"))["frames"]
    human = [f for f in frames if f["human_confirmed"]]
    groups = sorted({(f["video"], int(f["timestamp_s"] // 12)) for f in human})
    validation_groups = set(groups[::5])
    validation = [f for f in human if (f["video"], int(f["timestamp_s"] // 12)) in validation_groups]
    if not validation:
        raise ValueError("No human validation frames")
    train = [f for f in frames if f not in validation and all(
        f["video"] != v["video"] or abs(f["timestamp_s"]-v["timestamp_s"]) > 4
        for v in validation)]
    negatives = [f for f in original if f["keep"] and not any(b["keep"] for b in f["boxes"])]
    for subset in ("train", "val"):
        for kind in ("images", "labels"):
            (destination / kind / subset).mkdir(parents=True)
    detector = Detector("cuda")
    records = []
    examples = []
    for subset, items in (("train", train), ("val", validation)):
        for index, frame in enumerate(items):
            name = frame["id"]
            image_path = source / frame["image"]
            image = cv2.imread(str(image_path))
            if image is None or image.shape[:2] != (640, 640):
                raise ValueError(str(image_path))
            bodies = frame["boxes"]
            heads = [h for h in detector(image) if h["class_id"] == 0 and h["score"] >= args.head_threshold
                     and any(valid_head(h, b) for b in bodies)]
            heads.sort(key=lambda h: -h["score"])
            selected = []
            for head in heads:
                if any(all(min(head["box"][j+2], prior["box"][j+2]) >
                           max(head["box"][j], prior["box"][j]) for j in (0, 1))
                       for prior in selected):
                    continue
                selected.append(head)
            output_image = destination / "images" / subset / (name + ".png")
            os.symlink(image_path, output_image)
            labels = [line(1, b["box"]) for b in bodies]
            labels += [line(0, h["box"]) for h in selected]
            (destination / "labels" / subset / (name + ".txt")).write_text("\n".join(labels) + "\n")
            records.append({"id": name, "split": subset, "human_body": frame["human_confirmed"],
                            "body_count": len(bodies), "pseudo_head": selected,
                            "timestamp_s": frame["timestamp_s"], "video": frame["video"]})
            if selected and len(examples) < 24 and index % 13 == 0:
                for b in bodies:
                    x1,y1,x2,y2=map(int,b["box"]); cv2.rectangle(image,(x1,y1),(x2,y2),(0,255,0),2)
                for h in selected:
                    x1,y1,x2,y2=map(int,h["box"]); cv2.rectangle(image,(x1,y1),(x2,y2),(0,0,255),2)
                examples.append(cv2.resize(image,(320,320)))
    for frame in negatives:
        image_path = args.negative / frame["image"]
        if not image_path.is_file():
            raise FileNotFoundError(image_path)
        os.symlink(image_path.resolve(), destination / "images/val" / (frame["id"] + ".png"))
        (destination / "labels/val" / (frame["id"] + ".txt")).write_text("")
    (destination / "data.yaml").write_text(
        f"path: {destination}\ntrain: images/train\nval: images/val\nnames:\n  0: head\n  1: body\n")
    (destination / "provenance.json").write_text(json.dumps({"records":records,
        "negative_ids":[f["id"] for f in negatives], "head_threshold":args.head_threshold,
        "validation_groups":sorted(validation_groups)},indent=2))
    if examples:
        sheet = cv2.vconcat([cv2.hconcat(examples[i:i+4]) for i in range(0,len(examples)-3,4)])
        cv2.imwrite(str(destination/"head_review.jpg"), sheet)
    print(json.dumps({"train":len(train),"val_human":len(validation),"val_negative":len(negatives),
                      "pseudo_heads":sum(len(r["pseudo_head"]) for r in records),
                      "validation_groups":len(validation_groups)}))


if __name__ == "__main__":
    main()
