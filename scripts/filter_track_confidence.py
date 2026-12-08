"""Remove low-confidence MRZH boxes from an existing tracking result.

Human-confirmed boxes and tracker-only boxes (which have no detector score) are
kept. Frames that have no box left are removed so they cannot become implicit
negative samples.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path


def filter_frames(frames: list[dict], minimum: float) -> tuple[list[dict], int, int]:
    kept_frames: list[dict] = []
    removed_boxes = 0
    removed_frames = 0
    for frame in frames:
        kept = []
        for box in frame.get("boxes", []):
            confidence = box.get("detector_confidence")
            if (box.get("human") or confidence is None or
                    float(confidence) >= minimum):
                kept.append(box)
            else:
                removed_boxes += 1
        if not kept:
            removed_frames += 1
            continue
        frame["boxes"] = kept
        frame["human_confirmed"] = all(box.get("human", False) for box in kept)
        kept_frames.append(frame)
    return kept_frames, removed_boxes, removed_frames


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tracks", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--minimum", type=float, default=.75)
    args = parser.parse_args()
    if not 0 <= args.minimum <= 1:
        parser.error("置信度阈值必须在 0 到 1 之间")

    path = args.tracks.resolve()
    output = args.output.resolve()
    if output == path:
        parser.error("输出文件不能覆盖原始追踪结果")
    data = json.loads(path.read_text(encoding="utf-8-sig"))
    original_frames = data["frames"]
    original_boxes = sum(len(frame.get("boxes", [])) for frame in original_frames)
    frames, removed_boxes, removed_frames = filter_frames(original_frames, args.minimum)
    summary = data.get("summary", {})
    summary.update({
        "positive_candidate_photos": len(frames),
        "candidate_boxes": sum(len(frame["boxes"]) for frame in frames),
        "candidate_expansion_ratio": round(
            len(frames) / max(1, summary.get("human_positive_seed_photos", 1)), 2),
        "videos": {},
        "min_detector_confidence": args.minimum,
        "filtered_low_confidence_boxes": removed_boxes,
        "filtered_empty_frames": removed_frames,
    })
    for frame in frames:
        key = str(frame["video"])
        summary["videos"][key] = summary["videos"].get(key, 0) + 1
    summary["warning"] = (
        "追踪候选尚未经人工审核，不能将漏检自动当作负样本；"
        f"已移除 MRZH 置信度低于 {args.minimum:.2f} 的框"
    )
    data["frames"] = frames
    data["summary"] = summary
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(data, ensure_ascii=False, indent=2), encoding="utf-8")
    (output.parent / "summary.json").write_text(
        json.dumps(summary, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps({
        "input_frames": len(original_frames),
        "output_frames": len(frames),
        "input_boxes": original_boxes,
        "output_boxes": summary["candidate_boxes"],
        "removed_boxes": removed_boxes,
        "removed_empty_frames": removed_frames,
        "minimum": args.minimum,
    }, ensure_ascii=False))


if __name__ == "__main__":
    main()
