"""Locate red skull badges in BGR frames. All coordinates refer to the input image."""
from dataclasses import dataclass

import cv2
import numpy as np


@dataclass(frozen=True)
class Badge:
    x: int
    y: int
    diameter: int
    score: float
    bar: bool
    evidence: str

    def visible_point(self, width: int, height: int) -> tuple[int, int]:
        return min(width-1, max(0, self.x)), min(height-1, max(0, self.y))

    def bounds(self, width: int, height: int) -> tuple[int, int, int, int]:
        left = self.x - self.diameter // 2
        top = self.y - self.diameter // 2
        return max(0, left), max(0, top), min(width, left+self.diameter), min(height, top+self.diameter)


# Left half of a symmetric 26x26 red-contrast descriptor, quantized to 0..9.
# Source: recording frame 4320, [901:1005,244:348] in x,y, averaged with its mirror.
_HALF = """
1111111111124
1111211112225
1111112356415
1111125763225
1111266411235
1112563113678
1014631137899
1136411378999
1156211488999
1254111489999
1132111488999
0111111487789
3555211574247
2444212787536
0010002689888
0242101479997
0253100258996
0145200037997
0026310015775
1114521111477
1112452110146
1110145421014
1100013664214
1100000245314
1100000001114
1000001000001
"""
_left = np.array([list(row) for row in _HALF.split()], np.uint8)
_pattern = np.hstack((_left, _left[:, ::-1])) * 15
_templates = [cv2.resize(_pattern, (size, size)) for size in (22, 24, 26, 28, 30)]
_face = (_pattern >= 120).astype(np.uint8)


def _corr(patch, region):
    return float(cv2.matchTemplate(patch[region], _pattern[region], cv2.TM_CCOEFF_NORMED)[0, 0])


def _verify(frame, cx, cy, d):
    """Check the face, independent arcs and a horizontal health/shield strip."""
    patch = cv2.getRectSubPix(frame[:, :, :3], (3*d, d), (cx+d-0.5, cy-0.5))
    patch = cv2.resize(patch, (78, 26), interpolation=cv2.INTER_AREA)
    icon = patch[:, :26]
    b, g, r = cv2.split(icon[:, :, :3])
    red = cv2.subtract(r, cv2.max(b, g))
    strip = patch[7:16, 29:]
    color = (cv2.inRange(strip, (0, 58, 147), (94, 160, 255)) |
             cv2.inRange(strip, (154, 90, 0), (255, 210, 110)))
    # Count only real pixels, not edge pixels replicated by getRectSubPix.
    cols = min(49, max(0, int((frame.shape[1]-cx)*26/d)-16))
    bar = bool(np.count_nonzero(color[:, :cols], axis=1).max() >= 8)
    whole = _corr(red, np.s_[:, :])
    upper = _corr(red, np.s_[:13, :])
    lower = _corr(red, np.s_[13:, :])
    face = _corr(red, np.s_[7:20, 7:19])
    ring = max(_corr(red, np.s_[:, :6]), _corr(red, np.s_[:, 20:]))
    if ring < 0.27 or cv2.mean(red, mask=_face)[0] < 62:
        return None
    score = 0.55*whole + 0.25*face + 0.20*ring
    if bar:
        score += 0.045
    evidence = "full"
    # Notifications can obscure half the face. The bar is a bonus only;
    # unaccompanied skulls anywhere in the image are also valid.
    if whole >= 0.54 and max(upper, lower) >= 0.82 and max(face, ring) >= 0.50:
        partial = 0.78*max(upper, lower) + 0.22*max(face, ring) - (0 if bar else 0.025)
        if partial > score:
            score = partial
            evidence = "upper" if upper > lower else "lower"
    return Badge(cx, cy, d, round(min(1., score), 4), bar, evidence)


def detect(frame: np.ndarray, threshold: float = 0.79) -> list[Badge]:
    """Find all visible badges without requiring a health bar or previous frame."""
    height, width = frame.shape[:2]
    if min(width, height) < 24:
        return []
    small = cv2.resize(frame[:, :, :3], (width//2, height//2), interpolation=cv2.INTER_AREA)
    b, g, r = cv2.split(small[:, :, :3])
    red = cv2.subtract(r, cv2.max(b, g))
    mask = cv2.bitwise_and(cv2.inRange(red, 55, 190), cv2.inRange(r, 128, 255))
    contours, _ = cv2.findContours(mask, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    scale_x, scale_y = width/red.shape[1], height/red.shape[0]
    hits = []
    for contour in contours:
        x, y, w, h = cv2.boundingRect(contour)
        if not (5 <= w <= 60 and 0.72*w < h <= 2.7*w and cv2.contourArea(contour) > 0.25*w*h):
            continue
        if cv2.mean(b[y:y+h, x:x+w], mask=mask[y:y+h, x:x+w])[0] < 45:
            continue
        # The red face spans roughly 44% of the badge width. Search around
        # its center so a connected arc or a partly covered jaw can shift it.
        side = round(3.6*w)
        left, top = x+(w-side)//2, y+(h-side)//2
        patch = cv2.getRectSubPix(red, (side, side), (left+(side-1)/2, top+(side-1)/2))
        patch = cv2.resize(patch, (42, 42))
        best = 0.0
        for template in _templates:
            response = cv2.matchTemplate(patch, template, cv2.TM_CCOEFF_NORMED)
            _, value, _, (u, v) = cv2.minMaxLoc(response)
            if value > best:
                best, dx, dy, size = value, u, v, len(template)
        if best < 0.52:
            continue
        step = side/42
        cx = round((left+(dx+size/2)*step)*scale_x)
        cy = round((top+(dy+size/2)*step)*scale_y)
        hit = _verify(frame, cx, cy, round(size*step*scale_x))
        if hit and hit.score >= threshold:
            hits.append(hit)

    result = []
    for hit in sorted(hits, key=lambda item: -item.score):
        if all((hit.x-a.x)**2 + (hit.y-a.y)**2 > (max(hit.diameter, a.diameter)*0.42)**2 for a in result):
            result.append(hit)
    return result
