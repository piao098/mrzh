"""Shared same-frame badge pairing and torso estimates for live and recorded frames."""
from __future__ import annotations

import argparse
import csv
import json
import time
from dataclasses import dataclass
from datetime import datetime
from functools import lru_cache
from pathlib import Path

import cv2
import numpy as np

from .scan import IMAGES, read_image, save_image
from .skull import Badge, _face, _pattern, detect as detect_red


def torso_drop(gap: int, screen_height: int) -> float:
    """Power fit in full-screen pixel units. Cropping is not resizing."""
    scale = screen_height / 1440.0
    return scale * 45.56 * (gap / (200.0 * scale)) ** 1.657


@dataclass(frozen=True)
class BadgePair:
    red: Badge
    blue_x: int
    blue_y: int
    blue_diameter: int
    blue_score: float
    image_height: int
    screen_height: int

    @property
    def bar_y(self) -> int:
        return round((self.red.y + self.blue_y) / 2)

    @property
    def torso_x(self) -> int:
        return round((self.red.x + self.blue_x) / 2)

    @property
    def torso_y(self) -> int | None:
        gap = self.blue_x - self.red.x
        y = round(self.bar_y + torso_drop(gap, self.screen_height))
        return y if 0 <= y < self.image_height else None


@lru_cache(maxsize=128)
def _blue_template(size):
    return cv2.resize(_pattern, (size, size))


def _best_blue(frame: np.ndarray, red: Badge, *, min_gap_ratio: float = 2.53,
               max_gap_ratio: float = 3.13) -> tuple[int, int, int, float] | None:
    """Match the symmetric skull in two navy contrast maps, inside a narrow strip."""
    height, width = frame.shape[:2]
    d = red.diameter
    x0 = max(0, red.x + int(1.85*d))
    x1 = min(width, red.x + round((max_gap_ratio + .65)*d))
    pad = round(.7*d) + 2
    y0, y1 = max(0, red.y-pad), min(height, red.y+pad+1)
    region = frame[y0:y1, x0:x1]
    if region.size == 0:
        return None
    if region.shape[2] == 4:
        region = cv2.cvtColor(region, cv2.COLOR_BGRA2BGR)
    b, g, r = cv2.split(region[:, :, :3])
    # Limit the impact of the much brighter blue damage text and shield.
    contrast = np.minimum(cv2.subtract(b, g), 30)
    navy = cv2.bitwise_and(contrast, cv2.inRange(region[:, :, :3], (25, 0, 0), (140, 96, 90)))
    channels = (navy, contrast)
    step = 3 if d >= 135 else (2 if d >= 100 else 1)
    if step > 1:
        # Search large icons on a coarse grid, then refine the winning
        # location on unscaled pixels. Keep the small-icon path unchanged.
        dims = (region.shape[1]//step, region.shape[0]//step)
        if min(dims) < 1:
            return None
        coarse = [cv2.resize(c[:dims[1]*step, :dims[0]*step], dims,
                             interpolation=cv2.INTER_AREA) for c in channels]
    peaks = []
    tol = max(2, round(.08*d))
    for ratio in (.90, .95, 1., 1.05, 1.10):
        size = round(d*ratio)
        radius = size//2
        # Restrict valid *centers* before looking for peaks. A better match
        # outside this row must not suppress the correct one inside the row.
        left = max(0, red.x+round(min_gap_ratio*d)-x0-radius)
        right = min(region.shape[1]-size, red.x+round(max_gap_ratio*d)-x0-radius)
        top = max(0, red.y-tol-y0-radius)
        bottom = min(region.shape[0]-size, red.y+tol-y0-radius)
        if right < left or bottom < top:
            continue
        small = round(size/step)
        tpl = _blue_template(small)
        for index, channel in enumerate(channels):
            if step == 1:
                patch = channel[top:bottom+size, left:right+size]
            else:
                patch = coarse[index][top//step:bottom//step+small, left//step:right//step+small]
                if min(patch.shape) < small:
                    continue
            response = cv2.matchTemplate(patch, tpl, cv2.TM_CCOEFF_NORMED)
            _, score, _, (u, v) = cv2.minMaxLoc(response)
            px = max(left, min(right, (left//step+u)*step))
            py = max(top, min(bottom, (top//step+v)*step))
            cx, cy = x0+px+radius, y0+py+radius
            gap = cx-red.x
            if not (min_gap_ratio-.01)*size <= gap <= (max_gap_ratio + .01)*size:
                continue
            quality = score - .25*abs(gap/d-2.82) - abs(cy-red.y)/d
            if quality > -1.:
                peaks.append((quality, score, channel, size, px, py, left, right, top, bottom))

    # Stable order preserves the first winner on ties. Only the highest
    # ranked peak passing the original colour test needs full refinement.
    for _, score, channel, size, px, py, left, right, top, bottom in sorted(
            peaks, key=lambda peak: -peak[0]):
        sampled = region[py:py+size, px:px+size]
        face = cv2.resize(sampled, (26, 26), interpolation=cv2.INTER_AREA)
        blue, green, red_value = cv2.mean(face, mask=_face)[:3]
        if blue < max(green, red_value)+9:
            continue
        if step == 1:
            return x0+px+size//2, y0+py+size//2, size, round(score, 4)
        left, right = max(left, px-step), min(right, px+step)
        top, bottom = max(top, py-step), min(bottom, py+step)
        patch = channel[top:bottom+size, left:right+size]
        response = cv2.matchTemplate(patch, _blue_template(size), cv2.TM_CCOEFF_NORMED)
        _, score, _, (u,v) = cv2.minMaxLoc(response)
        cx, cy = x0+left+u+size//2, y0+top+v+size//2
        if not (min_gap_ratio-.01)*size <= cx-red.x <= (max_gap_ratio + .01)*size:
            return None
        return cx, cy, size, round(score,4)
    return None


def detect_pairs(frame: np.ndarray, red_threshold: float = .79,
                 blue_threshold: float = .64, *, screen_height: int | None = None,
                 focus_size: int | None = None, stats: dict | None = None,
                 focus_height: int | None = None) -> list[BadgePair]:
    """Return BGR frame-local pairs. Pass the original display height for crops."""
    if screen_height is None:
        screen_height = frame.shape[0]
    if screen_height < frame.shape[0] or screen_height <= 0:
        raise ValueError("屏幕高度不能小于采集高度")
    height, width = frame.shape[:2]
    left, top, right, bottom = 0, 0, width, height
    red_area = frame
    if focus_size is not None:
        if focus_height is None:
            focus_height = focus_size
        if min(focus_size, focus_height) <= 0:
            raise ValueError("中心区域宽高必须为正")
        left, top = max(0, (width-focus_size)//2), max(0, (height-focus_height)//2)
        right, bottom = min(width,left+focus_size), min(height,top+focus_height)
        # A valid red face is always left of and above the projected torso.
        # Keep its verification patch, including the optional health strip.
        pad = 2*round(64*screen_height/1440)
        red_area = frame[:bottom+pad, :right+pad]
    candidates = []
    # detect_red deduplicates in descending score order. A weaker result can
    # never suppress a strict hit, so one scan covers both previous passes.
    floor = max(.48, red_threshold - .29) if red_threshold >= .70 else red_threshold
    red_started = time.perf_counter()
    hits = detect_red(red_area, floor)
    red_ms = (time.perf_counter() - red_started) * 1000.0
    red_candidates = [r for r in hits if r.score >= red_threshold] or hits
    searches = matches = outside = 0
    blue_started = time.perf_counter()
    for red in red_candidates:
        if red.x >= right or red.y >= bottom:
            continue
        relaxed_red = red.score < red_threshold
        searches += 1
        blue = _best_blue(frame, red,
                          min_gap_ratio=2.35 if relaxed_red else 2.53,
                          max_gap_ratio=3.80 if relaxed_red else 3.13)
        blue_floor = max(.54, blue_threshold - .10) if relaxed_red else blue_threshold
        size_ratio = (blue[2] / red.diameter) if blue else 0.0
        if (blue and blue[3] >= blue_floor and
                (not relaxed_red or
                 (red.score >= .49 and .78 <= size_ratio <= 1.22))):
            matches += 1
            pair = BadgePair(red, *blue, height, screen_height)
            if focus_size is not None:
                y = pair.torso_y
                if y is None or not (left <= pair.torso_x < right and top <= y < bottom):
                    outside += 1
                    continue
            candidates.append(pair)

    accepted: list[BadgePair] = []
    for pair in sorted(candidates, key=lambda item: item.blue_score, reverse=True):
        duplicate = any(
            np.hypot(pair.blue_x-old.blue_x, pair.blue_y-old.blue_y)
            < .42 * max(pair.blue_diameter, old.blue_diameter)
            for old in accepted
        )
        if not duplicate:
            accepted.append(pair)
    blue_ms = (time.perf_counter() - blue_started) * 1000.0
    if stats is not None:
        stats.update(red_candidates=len(red_candidates), blue_searches=searches,
                     blue_matches=matches, outside_focus=outside,
                     red_ms=red_ms, blue_ms=blue_ms)
    return sorted(accepted, key=lambda item: (item.bar_y, item.torso_x))


def live_trace(buffer, width, height, screen_height, red_threshold, blue_threshold,
               focus_size=None, focus_height=None):
    """Synchronous native bridge. Never retain the DXGI buffer past this call."""
    pixels = np.frombuffer(buffer, dtype=np.uint8).reshape(height, width, 4)
    stats = {}
    hits = detect_pairs(pixels, red_threshold, blue_threshold, screen_height=screen_height,
                        focus_size=focus_size, focus_height=focus_height, stats=stats)
    points = [(pair.torso_x, y, min(pair.red.score, pair.blue_score),
             pair.red.x, pair.red.y, pair.blue_x, pair.blue_y,
             pair.red.score, pair.blue_score, pair.red.diameter, pair.blue_diameter)
            for pair in hits if (y := pair.torso_y) is not None]
    return (points, stats['red_candidates'], stats['blue_searches'],
            stats['blue_matches'], stats['outside_focus'], stats['red_ms'], stats['blue_ms'])


def live_points(*args, **kwargs):
    return [point[:7] for point in live_trace(*args, **kwargs)[0]]


def _annotate(frame: np.ndarray, pairs: list[BadgePair]) -> np.ndarray:
    out = frame.copy()
    for index, pair in enumerate(pairs, 1):
        red = pair.red
        mid = pair.torso_x, pair.bar_y
        cv2.line(out, (red.x, red.y), (pair.blue_x, pair.blue_y), (50, 225, 255), 1, cv2.LINE_AA)
        for x, y, d, color in [(red.x, red.y, red.diameter, (65, 50, 255)),
                              (pair.blue_x, pair.blue_y, pair.blue_diameter, (255, 178, 28))]:
            for ink, width in [((10, 10, 10), 5), (color, 3)]:
                cv2.circle(out, (x, y), d//2+2, ink, width, cv2.LINE_AA)
                cv2.drawMarker(out, (x, y), ink, cv2.MARKER_CROSS, 11, width-1, cv2.LINE_AA)
            anchor = (x-8, max(19, y-d//2-8))
            for ink, width in [((0, 0, 0), 4), ((255, 255, 255), 2)]:
                cv2.putText(out, str(index), anchor, 0, .6, ink, width, cv2.LINE_AA)
        cv2.circle(out, mid, 4, (0, 240, 255), -1, cv2.LINE_AA)
        if pair.torso_y is not None:
            point = mid[0], pair.torso_y
            for y in range(mid[1]+5, point[1]-10, 8):
                cv2.line(out, (mid[0], y), (mid[0], y+3), (0, 240, 255), 1)
            for ink, width in [((0, 0, 0), 5), ((105, 255, 40), 2)]:
                cv2.circle(out, point, max(8, red.diameter//10), ink, width, cv2.LINE_AA)
                cv2.drawMarker(out, point, ink, cv2.MARKER_CROSS, 17, width, cv2.LINE_AA)
    return out


def _tile(marked, pair, number, timestamp):
    h, w = marked.shape[:2]
    span = pair.blue_x-pair.red.x
    side = round(span*1.82)
    x = max(0, min(w-side, pair.torso_x-side//2))
    y = max(0, min(h-round(side*.7), pair.bar_y-round(span*.34)))
    crop = marked[y:y+round(side*.7), x:x+side]
    tile = np.full((346, 480, 3), (30, 25, 20), np.uint8)
    scale = min(472/crop.shape[1], 286/crop.shape[0])
    view = cv2.resize(crop, None, fx=scale, fy=scale)
    left = (480-view.shape[1])//2
    tile[4:4+view.shape[0], left:left+view.shape[1]] = view
    cv2.putText(tile, f"{timestamp:.2f}s   #{number}", (15, 311), 0, .52, (245, 245, 245), 1, cv2.LINE_AA)
    for col, label, ink in [(15, f"R {pair.red.x},{pair.red.y}", (105, 109, 255)),
                            (169, f"B {pair.blue_x},{pair.blue_y}", (255, 200, 100)),
                            (325, f"T {pair.torso_x},{pair.torso_y}" if pair.torso_y is not None else "T --", (115, 255, 103))]:
        cv2.putText(tile, label, (col, 335), 0, .53, ink, 1, cv2.LINE_AA)
    return tile


def _save_examples(source, output, hits, fps, limit, single):
    if not hits or not limit:
        return 0
    selected = np.linspace(0, len(hits)-1, min(limit, len(hits)), dtype=int)
    tiles = []
    cap = None if single else cv2.VideoCapture(str(source))
    try:
        for i in selected:
            n, pairs = hits[i]
            if single:
                frame = read_image(source)
            else:
                cap.set(cv2.CAP_PROP_POS_FRAMES, n)
                ok, frame = cap.read()
                if not ok:
                    raise ValueError(f"无法重新读取第 {n} 帧")
            marked = _annotate(frame, pairs)
            save_image(output / f"{n:06d}.jpg", marked)
            for number, pair in enumerate(pairs, 1):
                tiles.append(_tile(marked, pair, number, n/fps))
    finally:
        if cap is not None:
            cap.release()
    for start in range(0, len(tiles), 12):
        batch = tiles[start:start+12]
        cols = min(3, len(batch))
        batch.extend([np.zeros_like(tiles[0])] * (-len(batch) % cols))
        sheet = np.vstack([np.hstack(batch[j:j+cols]) for j in range(0, len(batch), cols)])
        save_image(output / f"sheet{start//12+1}.jpg", sheet)
    return len(selected)


def scan_video(source: Path, output: Path, every: int, max_examples: int,
               red_threshold: float, blue_threshold: float) -> None:
    single = source.suffix.lower() in IMAGES
    cap = None if single else cv2.VideoCapture(str(source))
    fps = 1 if single else cap.get(cv2.CAP_PROP_FPS)
    total = 1 if single else int(cap.get(cv2.CAP_PROP_FRAME_COUNT))
    if fps <= 0 or total <= 0:
        raise ValueError(f"无法读取视频：{source}")
    output.mkdir(parents=True, exist_ok=False)
    hits = []
    try:
        with (output / "positions.csv").open("w", encoding="utf-8-sig", newline="") as file:
            writer = csv.writer(file)
            writer.writerow(("frame", "time_s", "pair", "red_x", "red_y", "red_score",
                             "blue_x", "blue_y", "blue_diameter", "blue_score",
                             "torso_x", "torso_y", "red_diameter", "bar_x", "bar_y", "row_error"))
            for frame_index in range(0, total, every):
                if single:
                    frame = read_image(source)
                else:
                    if every > 1:
                        cap.set(cv2.CAP_PROP_POS_FRAMES, frame_index)
                    ok, frame = cap.read()
                    if not ok or round(cap.get(cv2.CAP_PROP_POS_FRAMES)) != frame_index+1:
                        raise RuntimeError(f"第 {frame_index} 帧解码或定位失败")
                timestamp = frame_index / fps
                pairs = detect_pairs(frame, red_threshold, blue_threshold)
                if pairs:
                    hits.append((frame_index, pairs))
                for number, pair in enumerate(pairs, 1):
                    writer.writerow((frame_index, round(timestamp, 4), number,
                                     pair.red.x, pair.red.y, pair.red.score,
                                     pair.blue_x, pair.blue_y, pair.blue_diameter,
                                     pair.blue_score, pair.torso_x if pair.torso_y is not None else None,
                                     pair.torso_y, pair.red.diameter, pair.torso_x, pair.bar_y,
                                     abs(pair.red.y-pair.blue_y)))
                if frame_index % (every * 100) == 0:
                    print(f"已扫描至 {frame_index}/{total} 帧，配对帧 {len(hits)}", flush=True)
    finally:
        if cap is not None:
            cap.release()
    examples = _save_examples(source, output, hits, fps, max_examples, single)
    summary = {"source": source.name, "fps": None if single else fps, "source_frames": total,
               "width": frame.shape[1], "height": frame.shape[0],
               "scan_interval_frames": every, "sampled_frames": len(range(0, total, every)),
               "paired_frames": len(hits), "multiple": sum(len(p)>1 for _, p in hits),
               "paired_detections": sum(len(p) for _, p in hits),
               "in_frame_estimates": sum(p.torso_y is not None for _, group in hits for p in group),
               "example_images": examples, "red_threshold": red_threshold,
               "blue_threshold": blue_threshold,
               "torso_estimate": "power fit: 45.56 * (gap1440/200)^1.657, scaled by image height"}
    (output / "summary.json").write_text(json.dumps(summary, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps(summary, ensure_ascii=False, indent=2))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, nargs="?")
    parser.add_argument("--out", type=Path)
    parser.add_argument("--every", type=int, default=30, help="每隔多少帧扫描一次；默认约 0.5 秒")
    parser.add_argument("--max-examples", type=int, default=36)
    parser.add_argument("--red-threshold", type=float, default=.79)
    parser.add_argument("--blue-threshold", type=float, default=.64)
    args = parser.parse_args()
    if not args.source:
        from tkinter.filedialog import askopenfilename
        name = askopenfilename(title="选择红蓝图标定位的图片或录像")
        if not name:
            return
        args.source = Path(name)
    if not all(0 <= score <= 1 for score in (args.red_threshold, args.blue_threshold)):
        parser.error("匹配分应在 0 到 1 之间")
    if not args.source.is_file() or args.every < 1 or args.max_examples < 0:
        parser.error("请指定有效视频、正扫描间隔和非负样例数量")
    output = args.out or Path("runs/skull_pair") / datetime.now().strftime("%Y%m%d_%H%M%S_%f")
    scan_video(args.source, output, args.every, args.max_examples,
               args.red_threshold, args.blue_threshold)
    print(f"输出目录：{output.resolve()}")


if __name__ == "__main__":
    main()
