"""Expand human-confirmed video boxes with local feature tracking and MRZH checks."""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
import math
import os
import shutil
import sys
import time
from collections import Counter, defaultdict
from pathlib import Path, PureWindowsPath

import cv2
import numpy as np
import onnxruntime as ort

from filter_track_confidence import filter_frames

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from python_test.core import decode_yolov8
from review_four import iou


def write_json(path, value):
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(json.dumps(value, ensure_ascii=False, indent=2), encoding="utf-8")
    os.replace(temporary, path)


def read_image(path):
    value = cv2.imdecode(np.fromfile(str(path), dtype=np.uint8), cv2.IMREAD_COLOR)
    if value is None:
        raise RuntimeError(f"图片读取失败: {path}")
    return value


def save_image(path, image):
    ok, data = cv2.imencode(".png", image)
    if not ok:
        raise RuntimeError(f"图片编码失败: {path}")
    data.tofile(str(path))


def clip(box, shape=(640, 640)):
    h, w = shape[:2]
    return np.array([max(0, min(w - 1, box[0])), max(0, min(h - 1, box[1])),
                     max(1, min(w, box[2])), max(1, min(h, box[3]))], dtype=np.float32)


def patch(gray, box):
    x1, y1, x2, y2 = np.round(clip(box, gray.shape)).astype(int)
    if x2 - x1 < 6 or y2 - y1 < 6:
        return None
    # Use the inner area to reduce static background entering the local reference.
    dx, dy = int((x2 - x1) * .08), int((y2 - y1) * .08)
    return cv2.resize(gray[y1+dy:y2-dy or None, x1+dx:x2-dx or None], (48, 64))


def correlation(a, b):
    if a is None or b is None or np.std(a) < 2 or np.std(b) < 2:
        return 0.0
    return float(cv2.matchTemplate(a, b, cv2.TM_CCOEFF_NORMED)[0, 0])


def local_motion(previous, current, box):
    """Follow corners inside a target, validating each point by backward flow."""
    x1, y1, x2, y2 = np.round(clip(box, previous.shape)).astype(int)
    width, height = x2 - x1, y2 - y1
    if width < 8 or height < 8:
        return None, {"reason": "small_box"}
    mask = np.zeros_like(previous)
    mx, my = max(1, round(width * .1)), max(1, round(height * .08))
    mask[y1+my:y2-my, x1+mx:x2-mx] = 255
    points = cv2.goodFeaturesToTrack(previous, maxCorners=100, qualityLevel=.01,
                                    minDistance=4, mask=mask, blockSize=5)
    if points is None or len(points) < 6:
        return None, {"reason": "few_features"}
    settings = dict(winSize=(25, 25), maxLevel=3,
                    criteria=(cv2.TERM_CRITERIA_EPS | cv2.TERM_CRITERIA_COUNT, 25, .02))
    moved, status, _ = cv2.calcOpticalFlowPyrLK(previous, current, points, None, **settings)
    if moved is None:
        return None, {"reason": "flow_missing"}
    returned, back_status, _ = cv2.calcOpticalFlowPyrLK(current, previous, moved, None, **settings)
    if returned is None:
        return None, {"reason": "return_missing"}
    fb_error = np.linalg.norm(points.reshape(-1, 2) - returned.reshape(-1, 2), axis=1)
    good = (status.ravel() == 1) & (back_status.ravel() == 1) & (fb_error <= 1.5)
    before, after = points.reshape(-1, 2)[good], moved.reshape(-1, 2)[good]
    if len(before) < 6:
        return None, {"reason": "inconsistent_flow", "features": int(len(before))}
    transform, inliers = cv2.estimateAffinePartial2D(before, after, method=cv2.RANSAC,
                                                   ransacReprojThreshold=2.5, maxIters=500)
    if transform is None or inliers is None:
        return None, {"reason": "motion_fit_failed"}
    inlier_count = int(inliers.sum())
    scale = math.hypot(transform[0, 0], transform[1, 0])
    angle = abs(math.atan2(transform[1, 0], transform[0, 0]))
    if inlier_count < 6 or inlier_count / len(before) < .5 or not .8 <= scale <= 1.25 or angle > .3:
        return None, {"reason": "unstable_motion", "inliers": inlier_count}
    center = np.array([(box[0]+box[2])/2, (box[1]+box[3])/2, 1.0])
    target = transform @ center
    delta = np.linalg.norm(target - center[:2])
    if delta > max(50, math.hypot(width, height) * .65):
        return None, {"reason": "position_jump"}
    # Avoid axis-aligned boxes expanding merely because the fitted patch rotates.
    predicted = clip([target[0] - width*scale/2, target[1] - height*scale/2,
                      target[0] + width*scale/2, target[1] + height*scale/2], current.shape)
    return predicted, {"features": len(before), "inliers": inlier_count,
                       "fb_error": float(np.median(fb_error[good])), "scale": scale}


class Detector:
    def __init__(self, device="auto"):
        options = ort.SessionOptions()
        options.intra_op_num_threads = 2
        options.inter_op_num_threads = 1
        available = ort.get_available_providers()
        if device == "cuda" and "CUDAExecutionProvider" not in available:
            raise RuntimeError("服务器的 ONNX Runtime 没有 CUDAExecutionProvider")
        providers = (["CUDAExecutionProvider", "CPUExecutionProvider"]
                     if device != "cpu" and "CUDAExecutionProvider" in available
                     else ["CPUExecutionProvider"])
        self.session = ort.InferenceSession(str(ROOT / "models/mrzh-fix.onnx"),
                                           sess_options=options, providers=providers)
        self.provider = self.session.get_providers()[0]
        self.input = self.session.get_inputs()[0].name
        self.output = self.session.get_outputs()[0].name

    def __call__(self, image):
        rgb = cv2.cvtColor(cv2.resize(image, (320, 320)), cv2.COLOR_BGR2RGB)
        tensor = np.ascontiguousarray(rgb.transpose(2, 0, 1)[None], dtype=np.float32) / 255
        raw = self.session.run([self.output], {self.input: tensor})[0]
        return [{"box": [o.x1, o.y1, o.x2, o.y2], "score": o.confidence,
                 "class_id": o.class_id} for o in decode_yolov8(raw, image.shape[:2], 320, .4, .45)]


def choose_detection(predicted, detections, gray, reference, class_id, min_confidence):
    choices = []
    a = np.asarray(predicted)
    wh = np.maximum(a[2:] - a[:2], 1)
    for detection in detections:
        if detection["class_id"] != class_id or detection["score"] < min_confidence:
            continue
        b = np.asarray(detection["box"])
        ratios = (b[2:] - b[:2]) / wh
        distance = np.linalg.norm(((a[:2]+a[2:])-(b[:2]+b[2:])) / (2*wh))
        overlap = iou(a, b)
        similarity = correlation(reference, patch(gray, b))
        if overlap < .25 or distance > .65 or np.any(ratios < .5) or np.any(ratios > 1.8):
            continue
        if similarity < .1:
            continue
        choices.append((overlap + .15 * detection["score"] + .15 * similarity, detection))
    if not choices:
        return None
    choices.sort(key=lambda item: -item[0])
    # Ambiguous close candidates are not used to jump onto another person.
    if len(choices) > 1 and choices[0][0] - choices[1][0] < .08:
        return None
    return choices[0][1]


def load_sources(review, video_dir=None):
    videos = {}
    for number in sorted({f["video"] for f in review["frames"]}):
        base = ROOT / "runs" / ("auto_fire" if number < 3 else "auto_fire_34") / f"video{number:02}"
        extraction = json.loads((base / "crops/extraction.json").read_text(encoding="utf-8-sig"))
        with (base / "crops/candidates.csv").open(encoding="utf-8-sig", newline="") as stream:
            rows = list(csv.DictReader(stream))
        by_stem = {PureWindowsPath(row["crop"]).stem: row for row in rows}
        by_index = {int(row["frame_index"]): row for row in rows}
        video = (str(video_dir / PureWindowsPath(extraction["video"]).name)
                 if video_dir else extraction["video"])
        capture = cv2.VideoCapture(video)
        if not capture.isOpened():
            raise RuntimeError(f"视频无法读取: {video}")
        fps = capture.get(cv2.CAP_PROP_FPS)
        count = int(capture.get(cv2.CAP_PROP_FRAME_COUNT))
        capture.release()
        videos[number] = {"base": base, "video": video, "fps": fps,
                          "count": count, "by_stem": by_stem, "by_index": by_index,
                          "seeds": [], "decisions": {}}
    for frame in review["frames"]:
        if not frame.get("reviewed"):
            continue
        source = videos[frame["video"]]
        stem = frame["id"][4:]
        row = source["by_stem"][stem]
        frame_index = int(row["frame_index"])
        source["decisions"][frame_index] = frame
        if not frame["keep"]:
            continue
        for box in frame["boxes"]:
            if not box["keep"]:
                continue
            # Preserve explicit head/body identity; generic person boxes are body.
            matching = sorted(box["sources"], key=lambda item: -item["score"])[0]
            class_id = 0 if matching.get("class") == "head" else 1
            source["seeds"].append({"id": frame["id"] + f"_b{box['index']}",
                                    "frame_index": frame_index, "box": box["box"],
                                    "class_id": class_id, "human": True})
    return videos


def make_windows(seeds, fps, frame_count, radius):
    merged = []
    reach = round(radius * fps)
    for seed in sorted(seeds, key=lambda item: item["frame_index"]):
        lo, hi = max(0, seed["frame_index"]-reach), min(frame_count-1, seed["frame_index"]+reach)
        if merged and lo <= merged[-1]["hi"]:
            merged[-1]["hi"] = max(hi, merged[-1]["hi"])
            merged[-1]["seeds"].append(seed)
        else:
            merged.append({"lo": lo, "hi": hi, "seeds": [seed]})
    return merged


def decode_window(source, window, interval, tracking_step):
    capture = cv2.VideoCapture(source["video"])
    capture.set(cv2.CAP_PROP_POS_FRAMES, window["lo"])
    index = round(capture.get(cv2.CAP_PROP_POS_FRAMES))
    origin = source["by_index"][window["seeds"][0]["frame_index"]]
    x, y, size = int(origin["crop_x"]), int(origin["crop_y"]), int(origin["crop_size"])
    stride = max(1, round(interval * source["fps"]))
    flow_stride = max(1, round(tracking_step * source["fps"]))
    seed_indices = {s["frame_index"] for s in window["seeds"]}
    images, grays, times, sampled = {}, {}, {}, set()
    while index <= window["hi"]:
        keep = index % flow_stride == 0 or index % stride == 0 or index in seed_indices
        if keep:
            ok, image = capture.read()
            if not ok:
                break
            actual_index = int(round(capture.get(cv2.CAP_PROP_POS_FRAMES))) - 1
            if actual_index != index:
                raise RuntimeError(f"视频帧位置不一致: requested={index}, decoded={actual_index}")
            crop = image[y:y+size, x:x+size]
            if crop.shape[:2] != (640, 640):
                raise RuntimeError(f"裁图尺寸不符: {crop.shape}")
            grays[index] = cv2.cvtColor(crop, cv2.COLOR_BGR2GRAY)
            times[index] = float(capture.get(cv2.CAP_PROP_POS_MSEC)) / 1000
            if index % stride == 0 or index in seed_indices:
                images[index] = crop.copy()
                sampled.add(index)
        elif not capture.grab():
            break
        index += 1
    capture.release()
    missing = seed_indices.difference(grays)
    if missing:
        raise RuntimeError(f"起点帧缺失: {sorted(missing)}")
    return images, grays, times, sampled, [x, y]


def proposal_allowed(source, frame_index, box):
    decision = source["decisions"].get(frame_index)
    if decision is None:
        return True
    if not decision["keep"] or not any(b["keep"] for b in decision["boxes"]):
        return False
    # At already reviewed frames, use the human boxes exactly, never new proposals.
    return False


def make_tracker(gray, box):
    tracker = cv2.TrackerCSRT_create()
    x1, y1, x2, y2 = map(float, box)
    tracker.init(cv2.cvtColor(gray, cv2.COLOR_GRAY2BGR),
                 (round(x1), round(y1), max(1, round(x2-x1)), max(1, round(y2-y1))))
    return tracker


def track_direction(seed, indices, grays, sampled, detected, reach, direction, decisions,
                    min_confidence):
    start = seed["frame_index"]
    box = np.asarray(seed["box"], dtype=np.float32)
    reference = patch(grays[start], box)
    previous = start
    previous_patch = reference
    last_detector = start
    tracker = make_tracker(grays[start], box)
    result, stop = [], "window_end"
    ordered = [i for i in indices if 0 < direction * (i-start) <= reach]
    if direction < 0:
        ordered.reverse()
    for index in ordered:
        if index in decisions and not decisions[index]["keep"]:
            stop = "human_rejected_frame"
            break
        # The target may move relative to scenery. CSRT follows the target patch;
        # optical flow is only an independent movement hint, never a hard gate.
        flow_box, flow_evidence = local_motion(grays[previous], grays[index], box)
        gray = grays[index]
        ok, rect = tracker.update(cv2.cvtColor(gray, cv2.COLOR_GRAY2BGR))
        if not ok:
            stop = "tracker_lost"
            break
        x, y, width, height = rect
        predicted = clip([x, y, x+width, y+height], gray.shape)
        if np.any(predicted[2:] - predicted[:2] < 6):
            stop = "small_box"
            break
        previous_width = box[2:] - box[:2]
        ratios = (predicted[2:] - predicted[:2]) / np.maximum(previous_width, 1)
        if np.any(ratios < .7) or np.any(ratios > 1.4):
            stop = "scale_jump"
            break
        evidence = {"reference_method": "CSRT", "flow_hint": flow_evidence,
                    "flow_agreement": float(iou(flow_box, predicted)) if flow_box is not None else None}
        next_patch = patch(gray, predicted)
        rolling_similarity = correlation(previous_patch, next_patch)
        anchor_similarity = correlation(reference, next_patch)
        if rolling_similarity < .12 and anchor_similarity < .12:
            stop = "appearance_jump"
            break
        observation = None
        if index in sampled:
            # The detector may locate a target after local texture drift. It
            # must still agree spatially with the tracked patch.
            observation = choose_detection(predicted, detected[index], gray, reference,
                                           seed["class_id"], min_confidence)
            if observation is not None:
                predicted = np.asarray(observation["box"], dtype=np.float32)
                last_detector = index
                next_patch = patch(gray, predicted)
                tracker = make_tracker(gray, predicted)
            # A seed-like local reference can bridge missed detections. Weak appearance
            # cannot run for the whole two seconds without fresh detector support.
            if observation is None and anchor_similarity < .18 and abs(index-last_detector) > 30:
                stop = "unsupported_appearance"
                break
            if rolling_similarity < .2 and observation is None:
                stop = "weak_reference"
                break
            confidence = float(observation["score"]) if observation is not None else None
            result.append({"frame_index": index, "box": predicted.tolist(), "seed": seed["id"],
                           "class_id": seed["class_id"], "human": False,
                           "detector_confidence": confidence,
                           "evidence": {**evidence, "anchor_similarity": anchor_similarity,
                                        "rolling_similarity": rolling_similarity,
                                        "detector_supported": observation is not None,
                                        "distance_frames": abs(index-start)}})
        previous, box, previous_patch = index, predicted, next_patch
    return result, stop


def process_window(source, number, window, detector, args, output):
    images, grays, times, sampled, origin = decode_window(source, window, args.interval, args.tracking_step)
    detections, reuse = {}, Counter()
    for index in sorted(sampled):
        row = source["by_index"].get(index)
        cache = source["base"] / "labels/legacy" / f"{PureWindowsPath(row['crop']).stem}.json" if row else None
        if cache and cache.exists():
            objects = json.loads(cache.read_text(encoding="utf-8-sig"))["objects"]
            detections[index] = [{"box": o["dino_box"], "score": float(o["dino_score"]),
                                  "class_id": int(o.get("legacy_class", 1))} for o in objects]
            reuse["cached_mrzh"] += 1
        else:
            detections[index] = detector(images[index])
            reuse["new_mrzh"] += 1
    proposals = defaultdict(list)
    stops = Counter()
    indices = sorted(grays)
    for seed in window["seeds"]:
        for direction in (-1, 1):
            candidates, stop = track_direction(seed, indices, grays, sampled, detections,
                                                round(args.radius*source["fps"]), direction,
                                                source["decisions"], args.min_detector_confidence)
            stops[stop] += 1
            for p in candidates:
                if proposal_allowed(source, p["frame_index"], p["box"]):
                    proposals[p["frame_index"]].append(p)
    # Explicit human decisions override inferred labels at their exact source frame.
    for index in sorted(sampled):
        decision = source["decisions"].get(index)
        if decision is not None and decision["keep"]:
            for b in decision["boxes"]:
                if b["keep"]:
                    seed_id = decision["id"] + f"_b{b['index']}"
                    matching_seed = next((seed for seed in window["seeds"] if seed["id"] == seed_id), None)
                    proposals[index].append({"frame_index": index, "box": b["box"],
                                             "seed": seed_id,
                                             "class_id": matching_seed["class_id"] if matching_seed else 1,
                                             "human": True,
                                             "detector_confidence": b["confidence"], "evidence": {}})
    rows = []
    for index, candidates in sorted(proposals.items()):
        # Prefer verified seeds, then detector-corrected tracks, then local appearance.
        candidates.sort(key=lambda p: (p["human"], p["detector_confidence"] is not None,
                                      p["evidence"].get("anchor_similarity", 1),
                                      -p["evidence"].get("distance_frames", 0)), reverse=True)
        kept = []
        for p in candidates:
            duplicate = next((q for q in kept if q["class_id"] == p["class_id"] and iou(q["box"], p["box"]) >= .4), None)
            if duplicate is None:
                p["supporting_seeds"] = [p["seed"]]
                kept.append(p)
            elif p["seed"] not in duplicate["supporting_seeds"]:
                duplicate["supporting_seeds"].append(p["seed"])
        frame_id = f"v{number:02}_f{index:06}"
        image_name = frame_id + ".png"
        save_image(output / "images" / image_name, images[index])
        rows.append({"id": frame_id, "video": number, "frame_index": index,
                     "timestamp_s": times[index], "image": "images/" + image_name,
                     "crop_origin": origin, "size": [640, 640], "boxes": kept,
                     "human_confirmed": all(p["human"] for p in kept)})
    return {"frames": rows, "stops": dict(stops), "cache": dict(reuse),
            "sampled": len(sampled), "tracking_frames": len(grays), "seeds": len(window["seeds"])}


def cap_review_frames(frames, target, mandatory_ids=frozenset()):
    """Keep every human decision and spread extra review frames across time."""
    if target <= 0 or len(frames) <= target:
        return frames
    human = [frame for frame in frames if frame["human_confirmed"] or
             frame["id"] in mandatory_ids]
    buckets = defaultdict(list)
    for frame in frames:
        if frame["id"] not in mandatory_ids and not frame["human_confirmed"]:
            buckets[(frame["video"], int(frame["timestamp_s"] / .2))].append(frame)
    for group in buckets.values():
        group.sort(key=lambda frame: -max((
            box["detector_confidence"] for box in frame["boxes"]
            if box["detector_confidence"] is not None), default=0))
    selected = list(human)
    keys = sorted(buckets)
    slots = target - len(selected)
    if slots <= 0:
        selected = human
    elif slots <= len(keys):
        # Sample across the entire recording timeline, including later videos.
        positions = ([round(i * (len(keys) - 1) / (slots - 1))
                      for i in range(slots)] if slots > 1 else [len(keys) // 2])
        selected.extend(buckets[keys[position]].pop(0) for position in positions)
    else:
        while len(selected) < target and keys:
            next_keys = []
            for key in keys:
                if len(selected) >= target:
                    break
                selected.append(buckets[key].pop(0))
                if buckets[key]:
                    next_keys.append(key)
            keys = next_keys
    selected.sort(key=lambda frame: (frame["video"], frame["frame_index"]))
    return selected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--review", type=Path, default=Path.home()/"Desktop/review_all.json")
    parser.add_argument("--output", type=Path, default=ROOT/"runs/local_expand")
    parser.add_argument("--radius", type=float, default=2)
    parser.add_argument("--interval", type=float, default=.1)
    parser.add_argument("--tracking-step", type=float, default=1/30)
    parser.add_argument("--limit-windows", type=int, default=0)
    parser.add_argument("--min-detector-confidence", type=float, default=.75)
    parser.add_argument("--allow-tracker-only", action="store_true")
    parser.add_argument("--target-photos", type=int, default=0)
    parser.add_argument("--video-dir", type=Path)
    parser.add_argument("--device", choices=("auto", "cpu", "cuda"), default="auto")
    args = parser.parse_args()
    if args.radius <= 0 or args.interval <= 0 or not 0 < args.tracking_step <= args.interval:
        parser.error("时间参数必须为正数，中间帧间隔不得超过保存间隔")
    if not 0 <= args.min_detector_confidence <= 1:
        parser.error("MRZH 置信度阈值必须在 0 到 1 之间")
    if args.target_photos < 0:
        parser.error("目标图片数量不得为负数")
    cv2.setNumThreads(2)
    review_bytes = args.review.read_bytes()
    review = json.loads(review_bytes.decode("utf-8-sig"))
    if review.get("version") != 2 or review.get("coordinate_space") != "crop_xyxy_pixels":
        parser.error("需要审核页 version=2 的裁图坐标审核导出")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    settings = {"review_sha256": hashlib.sha256(review_bytes).hexdigest(), "radius_s": args.radius,
                "interval_s": args.interval, "tracking_step_s": args.tracking_step,
                "sam2_used": False, "algorithm": "target_CSRT_flow_hint_MRZH_v2",
                "limit_windows": args.limit_windows,
                "min_detector_confidence": args.min_detector_confidence,
                "require_detector_on_candidate_frame": not args.allow_tracker_only,
                "target_photos": args.target_photos,
                "video_dir": str(args.video_dir.resolve()) if args.video_dir else None,
                "device": args.device}
    setting_path = output / "settings.json"
    if setting_path.exists() and json.loads(setting_path.read_text(encoding="utf-8")) != settings:
        parser.error("输出目录参数不一致，请使用新目录")
    write_json(setting_path, settings)
    shutil.copy2(args.review, output / "seed_review.json")
    (output / "images").mkdir(exist_ok=True)
    (output / "windows").mkdir(exist_ok=True)
    sources = load_sources(review, args.video_dir)
    detector = Detector(args.device)
    jobs = []
    for number, source in sources.items():
        for window in make_windows(source["seeds"], source["fps"], source["count"], args.radius):
            jobs.append((number, window))
    if args.limit_windows:
        # Select samples across videos rather than only the earliest recording.
        by_video = defaultdict(list)
        for number, window in jobs:
            by_video[number].append((number, window))
        jobs = []
        for offset in range(max(map(len, by_video.values()), default=0)):
            for group in by_video.values():
                if offset < len(group):
                    jobs.append(group[offset])
        jobs = jobs[:args.limit_windows]
    all_frames, stats, started = [], [], time.monotonic()
    original_positives = sum(f["keep"] and any(b["keep"] for b in f["boxes"]) for f in review["frames"])
    for count, (number, window) in enumerate(jobs, 1):
        checkpoint = output / "windows" / f"v{number:02}_{window['lo']:06}_{window['hi']:06}.json"
        if checkpoint.exists():
            result = json.loads(checkpoint.read_text(encoding="utf-8"))
        else:
            result = process_window(sources[number], number, window, detector, args, output)
            write_json(checkpoint, result)
        all_frames.extend(result["frames"])
        stats.append({k: v for k, v in result.items() if k != "frames"})
        progress = {"phase": "tracking", "windows_done": count, "windows_total": len(jobs),
                    "photos": len(all_frames), "elapsed_s": round(time.monotonic()-started, 1)}
        write_json(output / "progress.json", progress)
        print(json.dumps(progress), flush=True)
    all_frames.sort(key=lambda f: (f["video"], f["frame_index"]))
    all_frames, removed_boxes, removed_tracker_boxes, removed_frames = filter_frames(
        all_frames, args.min_detector_confidence, not args.allow_tracker_only)
    photos_before_cap = len(all_frames)
    all_frames = cap_review_frames(all_frames, args.target_photos)
    assert len({f["id"] for f in all_frames}) == len(all_frames), "重复帧"
    summary = {"human_positive_seed_photos": original_positives, "target_positive_photos": original_positives*10,
               "positive_candidate_photos": len(all_frames), "candidate_boxes": sum(len(f["boxes"]) for f in all_frames),
               "human_seed_photos_included": sum(f["human_confirmed"] for f in all_frames),
               "candidate_expansion_ratio": round(len(all_frames)/max(1, original_positives), 2),
               "videos": dict(Counter(f["video"] for f in all_frames)), "windows": stats,
               "filtered_low_confidence_boxes": removed_boxes,
               "filtered_tracker_only_boxes": removed_tracker_boxes,
               "filtered_empty_frames": removed_frames,
               "candidate_photos_before_cap": photos_before_cap,
               "detector_provider": detector.provider,
               "warning": "追踪候选尚未经人工审核，不能将漏检自动当作负样本", **settings}
    write_json(output / "tracks.json", {"frames": all_frames, "summary": summary})
    write_json(output / "summary.json", summary)
    write_json(output / "progress.json", {"phase": "complete", "photos": len(all_frames),
                                          "target": original_positives*10})
    print(json.dumps({k: v for k, v in summary.items() if k != "windows"}, ensure_ascii=False), flush=True)


if __name__ == "__main__":
    main()
