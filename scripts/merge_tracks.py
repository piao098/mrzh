"""Merge disjoint server tracking runs into one bounded chronological review set."""
from __future__ import annotations

import argparse
import hashlib
import json
import shutil
from collections import Counter
from pathlib import Path

from local_track import cap_review_frames


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runs", type=Path, nargs="+", required=True)
    parser.add_argument("--prior", type=Path, required=True,
                        help="上一版严格审核目录；其图片和框全部保留")
    parser.add_argument("--review", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--target", type=int, default=1000)
    args = parser.parse_args()
    output = args.output.resolve()
    if output.exists():
        parser.error("输出目录已存在，请保留旧结果并使用新目录")
    if args.target <= 0:
        parser.error("目标图片数必须为正数")
    original = json.loads(args.review.read_text(encoding="utf-8-sig"))
    expected_human = sum(frame["keep"] and any(box["keep"] for box in frame["boxes"])
                         for frame in original["frames"])
    by_id, sources = {}, {}
    for directory in args.runs:
        directory = directory.resolve()
        settings = json.loads((directory / "settings.json").read_text(encoding="utf-8"))
        if (settings.get("radius_s") != 4 or
                abs(settings.get("interval_s", 0) - 1 / 60) > 1e-6 or
                settings.get("min_detector_confidence") != .75 or
                not settings.get("require_detector_on_candidate_frame")):
            raise ValueError("追踪参数不一致: " + str(directory))
        run = json.loads((directory / "tracks.json").read_text(encoding="utf-8"))
        for frame in run["frames"]:
            if frame["id"] in by_id:
                raise ValueError("重复帧: " + frame["id"])
            sources[frame["id"]] = directory
            by_id[frame["id"]] = frame
    prior = args.prior.resolve()
    prior_frames = json.loads((prior / "tracks.json").read_text(encoding="utf-8"))["frames"]
    mandatory_ids = {frame["id"] for frame in prior_frames}
    for frame in prior_frames:
        sources[frame["id"]] = prior
        by_id[frame["id"]] = frame
    frames = list(by_id.values())
    frames.sort(key=lambda frame: (frame["video"], frame["frame_index"]))
    pool_size = len(frames)
    frames = cap_review_frames(frames, args.target, mandatory_ids)
    if not mandatory_ids.issubset({frame["id"] for frame in frames}):
        raise ValueError("旧版审核候选未完整保留")
    human_count = sum(frame["human_confirmed"] for frame in frames)
    if human_count != expected_human:
        raise ValueError(f"人工起点不完整: {human_count}/{expected_human}")

    (output / "images").mkdir(parents=True)
    for frame in frames:
        image_name = Path(frame["image"]).name
        source = sources[frame["id"]] / frame["image"]
        if not source.is_file():
            raise FileNotFoundError(source)
        frame["image"] = "images/" + image_name
        shutil.copy2(source, output / frame["image"])
    summary = {
        "human_positive_seed_photos": expected_human,
        "target_positive_photos": args.target,
        "candidate_pool_photos": pool_size,
        "prior_candidate_photos_preserved": len(prior_frames),
        "new_candidate_photos_selected": len(frames) - len(prior_frames),
        "positive_candidate_photos": len(frames),
        "candidate_boxes": sum(len(frame["boxes"]) for frame in frames),
        "human_seed_photos_included": human_count,
        "candidate_expansion_ratio": round(len(frames) / expected_human, 2),
        "videos": dict(Counter(str(frame["video"]) for frame in frames)),
        "source_runs": [str(directory.resolve()) for directory in args.runs],
        "prior_run": str(prior),
        "review_sha256": hashlib.sha256(args.review.read_bytes()).hexdigest(),
        "radius_s": 4,
        "interval_s": 1 / 60,
        "min_detector_confidence": .75,
        "require_detector_on_candidate_frame": True,
        "warning": "新增候选尚未经人工审核，不得将漏检自动当作负样本",
    }
    (output / "tracks.json").write_text(
        json.dumps({"frames": frames, "summary": summary}, ensure_ascii=False, indent=2),
        encoding="utf-8")
    (output / "summary.json").write_text(
        json.dumps(summary, ensure_ascii=False, indent=2), encoding="utf-8")
    (output / "settings.json").write_text(json.dumps({
        "radius_s": 4, "interval_s": 1 / 60,
        "min_detector_confidence": .75,
        "require_detector_on_candidate_frame": True,
        "target_photos": args.target,
    }, ensure_ascii=False, indent=2), encoding="utf-8")
    (output / "progress.json").write_text(json.dumps({
        "phase": "complete", "photos": len(frames), "target": args.target,
    }, ensure_ascii=False, indent=2), encoding="utf-8")
    shutil.copy2(args.review, output / "seed_review.json")
    print(json.dumps({"pool": pool_size, "selected": len(frames),
                      "prior_preserved": len(prior_frames), "human": human_count,
                      "videos": summary["videos"]}, ensure_ascii=False))


if __name__ == "__main__":
    main()
