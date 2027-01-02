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


# Legacy skull corrections every 25 px from 175 to 475 at 1440p.
# Fade back to the original power curve outside the measured interval.
DROP_CORRECTION = (0., 6.1, 8.6, 4.4, -.4, 3.1, 7.1, 3.9, -1.4, -5., -.1, 2.8, 0.)


def torso_drop(gap: int, screen_height: int) -> float:
    """Correct the vertical offset in full-screen units. Cropping is not resizing."""
    scale = screen_height / 1440.0
    d = gap / scale
    drop = 45.56 * (d / 200.) ** 1.657
    pos = (d - 175.) / 25.
    if 0 <= pos < len(DROP_CORRECTION) - 1:
        i = int(pos)
        lo = DROP_CORRECTION[i]
        drop += lo + (pos - i) * (DROP_CORRECTION[i+1] - lo)
    return scale * drop


def _close_weight(gap: int, scale: float) -> float:
    # Flat across the usual 400–402 px measurement jitter.
    return min(1., max(0., (gap / scale - 396.) / 4.))


def ring_focus_top(top: int, gap: int, screen_height: int) -> int:
    """Only the upper edge needs extra room when the rings rise at close range."""
    scale = screen_height / 1440.
    return max(0, top - round(120. * scale * _close_weight(gap, scale)))


def chest_drop(gap: int, screen_height: int) -> float:
    """Use the fitted ring projection plus a close-range offset in display pixels."""
    scale = screen_height / 1440.
    base = scale * 43.83754 * (gap / (200. * scale)) ** 1.63759
    # Ring spacing saturates around 400 px while the visible chest keeps dropping.
    return base + 24. * scale * _close_weight(gap, scale)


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
        project = chest_drop if self.red.evidence == "ring" else torso_drop
        y = round(self.bar_y + project(gap, self.screen_height))
        return y if 0 <= y < self.image_height else None


# Radii relative to the coloured disc, measured on the clean ring icon.
# Avoid the transparent gap and sample just inside each printed edge.
_axis = (np.arange(32) - 15.5) / 16
_radius = np.hypot(_axis[:, None], _axis)
_dot = (_radius < .20).astype(np.uint8)
_rim = ((_radius > .74) & (_radius < .93)).astype(np.uint8)
_gap = ((_radius > .34) & (_radius < .62)).astype(np.uint8)


def _rings(contrast, minimum, maximum, threshold):
    mask = cv2.inRange(contrast, 64, 255)
    for contour in cv2.findContours(mask, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)[0]:
        x, y, w, h = cv2.boundingRect(contour)
        if not (minimum <= w <= maximum and .88*w <= h <= 1.12*w
                # A shield may split the outer ring, leaving a C-shaped contour.
                and cv2.contourArea(contour) > .20*w*h):
            continue
        patch = cv2.resize(mask[y:y+h, x:x+w], (32, 32))
        dot = cv2.mean(patch, mask=_dot)[0] / 255
        rim = cv2.mean(patch, mask=_rim)[0] / 255
        gap = cv2.mean(patch, mask=_gap)[0] / 255
        score = .25*dot + .5*rim + .25*(1-gap)
        if dot >= .55 and rim >= .65 and gap < .40 and score >= threshold:
            yield x+w/2, y+h/2, (w+h)/2, round(score, 4)


def _ring_blue(frame, red, diameter, threshold):
    # The horizontal span is ~3.16 coloured diameters (2.82 including outlines).
    x0, y0 = max(0, red.x+int(2.18*diameter)), max(0, red.y-round(.72*diameter))
    patch = frame[y0:red.y+round(.72*diameter), x0:red.x+round(4.1*diameter)]
    if not patch.size:
        return None
    contrast = _contrast(patch, True)
    best = None
    for x, y, d, score in _rings(contrast, .88*diameter, 1.12*diameter, threshold):
        cx, cy = x0+round(x), y0+round(y)
        ratio = (cx-red.x) / ((diameter+d)*.5)
        if 2.96 <= ratio <= 3.36 and abs(cy-red.y) <= max(2, .06*diameter):
            rank = score - abs(ratio-3.16) - abs(cy-red.y)/diameter
            if best is None or rank > best[0]:
                best = rank, (cx, cy, round(d*1.12), score)
    return best[1] if best else None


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
    # Weak skull matches include point markers and damage text on ring footage.
    # Only fall back on a positive skull identification.
    red_started = time.perf_counter()
    rings = []
    if min(red_area.shape[:2]) >= 24:
        h, w = red_area.shape[:2]
        small = cv2.resize(red_area, (w//2, h//2), interpolation=cv2.INTER_AREA)
        contrast = _contrast(small, False)
        sx = red_area.shape[1] / contrast.shape[1]
        sy = red_area.shape[0] / contrast.shape[0]
        for x, y, d, score in _rings(contrast, 12, 94*screen_height/1440, red_threshold):
            red = Badge(round(x*sx), round(y*sy), round(d*sx*1.12), score, False, "ring")
            if red.x < right and red.y < bottom:
                rings.append((red, d*sx))
    ring_start = time.perf_counter()
    for red, diameter in rings:
        blue = _ring_blue(frame, red, diameter, blue_threshold)
        if blue:
            candidates.append(BadgePair(red, *blue, height, screen_height))
    ring_ms = (time.perf_counter() - ring_start) * 1000.
    red_candidates = [] if candidates else detect_red(red_area, red_threshold)
    red_ms = (time.perf_counter() - red_started) * 1000.0 - ring_ms
    searches, matches, outside = len(rings), len(candidates), 0
    blue_started = time.perf_counter()
    for red in red_candidates:
        if red.x >= right or red.y >= bottom:
            continue
        searches += 1
        blue = _best_blue(frame, red)
        if blue and blue[3] >= blue_threshold:
            matches += 1
            pair = BadgePair(red, *blue, height, screen_height)
            candidates.append(pair)

    accepted: list[BadgePair] = []
    for pair in sorted(candidates, key=lambda item: item.blue_score, reverse=True):
        if focus_size is not None:
            y = pair.torso_y
            upper = (ring_focus_top(top, pair.blue_x - pair.red.x, screen_height)
                     if pair.red.evidence == "ring" else top)
            if y is None or not (left <= pair.torso_x < right and upper <= y < bottom):
                outside += 1
                continue
        duplicate = any(
            np.hypot(pair.blue_x-old.blue_x, pair.blue_y-old.blue_y)
            < .42 * max(pair.blue_diameter, old.blue_diameter)
            for old in accepted
        )
        if not duplicate:
            accepted.append(pair)
    blue_ms = (time.perf_counter() - blue_started) * 1000.0 + ring_ms
    if stats is not None:
        stats.update(red_candidates=len(red_candidates)+len(rings), blue_searches=searches,
                     blue_matches=matches, outside_focus=outside,
                     red_ms=red_ms, blue_ms=blue_ms)
    return sorted(accepted, key=lambda item: (item.bar_y, item.torso_x))


def live_trace(buffer, width, height, screen_height, red_threshold, blue_threshold,
               focus_size=None, focus_height=None, include_ring=False):
    """Synchronous native bridge. Never retain the DXGI buffer past this call."""
    pixels = np.frombuffer(buffer, dtype=np.uint8).reshape(height, width, 4)
    stats = {}
    hits = detect_pairs(pixels, red_threshold, blue_threshold, screen_height=screen_height,
                        focus_size=focus_size, focus_height=focus_height, stats=stats)
    points = [(pair.torso_x, y, min(pair.red.score, pair.blue_score),
             pair.red.x, pair.red.y, pair.blue_x, pair.blue_y,
             pair.red.score, pair.blue_score, pair.red.diameter, pair.blue_diameter,
             pair.red.evidence == "ring")
            for pair in hits if (y := pair.torso_y) is not None]
    if not include_ring:  # Older native panels unpack exactly eleven fields.
        points = [p[:11] for p in points]
    return (points, stats['red_candidates'], stats['blue_searches'],
            stats['blue_matches'], stats['outside_focus'], stats['red_ms'], stats['blue_ms'])


def live_points(*args, **kwargs):
    return [point[:7] for point in live_trace(*args, **kwargs)[0]]


# A complete ring fixes the row and scale. On the other side, sample the
# centre, transparent band, two rim radii and background along 24 rays.
_angles = np.arange(24) * (np.pi/12)
_radii = np.array([.12, .46, .81, .90, 1.12])[:, None] / 2
_ray_x, _ray_y = _radii*np.cos(_angles), _radii*np.sin(_angles)
_spans = np.linspace(3., 3.32, 9)


def _contrast(patch, blue):
    # Legacy side names: left #FF00A2, right #00FFB3. OpenCV hue uses half-degrees.
    hue = 81 if blue else 161
    hsv = cv2.cvtColor(patch, cv2.COLOR_BGR2HSV)
    return cv2.inRange(hsv, (hue-6, 110, 90), (hue+6, 255, 255))


def _partial_ring(frame, x, y, diameter, blue):
    centres = x + (1 if blue else -1) * diameter * _spans
    u = np.rint(centres[:, None, None] + diameter*_ray_x - .5).astype(np.int32)
    v = np.rint(y + diameter*_ray_y - .5).astype(np.int32)
    x0, x1, y0, y1 = u.min(), u.max()+1, v.min(), v.max()+1
    if x0 < 0 or y0 < 0 or x1 > frame.shape[1] or y1 > frame.shape[0]:
        return None
    contrast = _contrast(frame[y0:y1, x0:x1], blue)
    dot, gap, inner, outer, bg = (contrast[v-y0, u-x0] >= 64).transpose(1, 0, 2)
    edge = inner & outer & ~bg
    arc = edge & ~gap
    arcs, edges, dots = arc.sum(1), edge.sum(1), dot.sum(1)
    quarters = (arc.reshape(-1, 4, 6).sum(2) >= 2).sum(1)
    # A covered centre needs independent inner AND outer boundaries in
    # three quadrants. A filled gap instead needs a nearly intact outline.
    clear = (quarters >= 3) & (arcs >= 12) & (edges >= 13)
    filled = ((edges >= 20) & (dots >= 20) & (arcs >= 7)
              & (edge.reshape(-1, 4, 6).sum(2) >= 3).all(1))
    valid = clear | filled
    if not valid.any():
        return None
    rank = arcs + .3*dots + .5*edges - 14*np.abs(_spans-3.16)
    n = np.where(valid, rank, -np.inf).argmax()
    return round(float(centres[n])), int(arcs[n]), round(float(rank[n])/43.2, 4)


def recover_ring(frame, anchor, screen_height, red_threshold, blue_threshold, focus, focus_height):
    """Only a previous strict pair can seed a local, same-frame recheck."""
    height, width = frame.shape[:2]
    left, top = max(0, (width-focus)//2), max(0, (height-focus_height)//2)
    diameter = (anchor[5]-anchor[3])/3.16
    reach = 100*screen_height/1440
    margin = round(reach + .65*diameter + 5)
    result = None
    for blue in (True, False):
        px, py = anchor[5:7] if blue else anchor[3:5]
        x0, y0 = max(0, px-margin), max(0, py-margin)
        patch = frame[y0:py+margin, x0:px+margin]
        for u, v, d, score in _rings(_contrast(patch, blue), .85*diameter, 1.15*diameter,
                                     max(.79, blue_threshold if blue else red_threshold)):
            x, y = x0+u, y0+v
            if (x-px)**2+(y-py)**2 > reach**2:
                continue
            other = _partial_ring(frame, x, y, d, not blue)
            if other is None:
                continue
            ox, rays, quality = other
            rx, bx = (ox, round(x)) if blue else (round(x), ox)
            cx, cy = round((rx+bx)/2), round(y+chest_drop(bx-rx, screen_height))
            upper = ring_focus_top(top, bx-rx, screen_height)
            if not (left <= cx < min(width, left+focus) and upper <= cy < min(height, top+focus_height)):
                continue
            rs, bs = (quality, score) if blue else (score, quality)
            size = round(d*1.12)
            point = (cx, cy, min(rs, bs), rx, round(y), bx, round(y), rs, bs, size, size, True)
            if result is not None:
                # Both directions can confirm the same pair at full resolution.
                previous = result[0]
                if max(abs(point[i]-previous[i]) for i in range(3, 7)) > max(3, .1*d):
                    return None
                if previous[2] >= point[2]:
                    continue
            result = point, 2 if blue else 1, rays
    return result


class RingTrace:
    """Per-stream state; retain only numeric coordinates, never capture buffers."""
    def __init__(self):
        self.reset()

    def reset(self):
        self.anchor = None

    def __call__(self, buffer, width, height, screen_height, red, blue, focus, focus_height,
                 now_ms=None):
        if now_ms is None:
            now_ms = time.perf_counter()*1000
        settings = width, height, screen_height, red, blue, focus, focus_height
        strict = live_trace(buffer, *settings, True)
        points = strict[0]
        side = rays = 0
        elapsed = 0.
        if points:
            self.anchor = points[0] if len(points) == 1 and points[0][-1] else None
            self.settings, self.stamp = settings, now_ms
        elif self.anchor is not None:
            if (settings != self.settings or not 0 <= now_ms-self.stamp < 300
                    or red > .79001 or blue > .64001):
                self.reset()
            elif not strict[4]:  # An unrelated off-centre pair cannot renew the anchor.
                start = time.perf_counter()
                frame = np.frombuffer(buffer, np.uint8).reshape(height, width, 4)
                hit = recover_ring(frame, self.anchor, screen_height, red, blue, focus, focus_height)
                if hit:
                    point, side, rays = hit
                    points.append(point)
                elapsed = (time.perf_counter()-start)*1000
        return (*strict, side, rays, elapsed)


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
                             "torso_x", "torso_y", "red_diameter", "bar_x", "bar_y", "row_error", "icon"))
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
                                     abs(pair.red.y-pair.blue_y),
                                     "ring" if pair.red.evidence == "ring" else "skull"))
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
               "torso_estimate": "ring: chest82+down24; skull: curve394; scaled by display height"}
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
