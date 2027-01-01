"""Locate red skull badges in BGR frames. All coordinates refer to the input image."""
from dataclasses import dataclass

import cv2
import numpy as np

try:
    import _pair_pixels
except ImportError:
    _pair_pixels = None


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


def _badge_patch(frame, cx, cy, d, units):
    """Sample one or more badge widths at the original pixel alignment."""
    h, w = frame.shape[:2]
    x, y = cx - d//2, cy - d//2
    width = units*d
    if (d % 2 and x >= 1 and y >= 1 and x+width <= w and y+d <= h
            and _pair_pixels is not None and frame.dtype == np.uint8
            and frame.shape[2] == 4 and frame.strides[1:] == (4, 1)):
        patch = np.empty((d, width, 3), np.uint8)
        _pair_pixels.half_pixel(frame[y-1:y+d, x-1:x+width], patch)
    elif d % 2 == 0 and x >= 0 and y >= 0 and x+width <= w and y+d <= h:
        patch = frame[y:y+d, x:x+width]
    else:
        # Include both neighbours for fractional sampling, replicating only
        # at the original image boundary. getRectSubPix needs BGR here.
        left, top = max(0, x-1), max(0, y-1)
        patch = frame[top:y+d+1, left:x+width+1]
        if patch.shape[2] == 4:
            patch = cv2.cvtColor(patch, cv2.COLOR_BGRA2BGR)
        center = cx+(width-d)/2-left-0.5, cy-top-0.5
        patch = cv2.getRectSubPix(patch, (width, d), center)
    if patch.shape[2] == 4:
        patch = cv2.cvtColor(patch, cv2.COLOR_BGRA2BGR)
    return cv2.resize(patch, (units*26, 26), interpolation=cv2.INTER_AREA)


def _verify(frame, cx, cy, d):
    """Check the face, independent arcs and a horizontal health/shield strip."""
    # Only split downsampling: upsampling a small icon alone would change
    # interpolation at its right edge. The strip may extend past the crop.
    split = d >= 26 and cx-d//2 >= 1 and cx-d//2+d <= frame.shape[1]
    patch = _badge_patch(frame, cx, cy, d, 1 if split else 3)
    icon = patch[:, :26]
    b, g, r = cv2.split(icon[:, :, :3])
    red = cv2.subtract(r, cv2.max(b, g))
    if cv2.mean(red, mask=_face)[0] < 62:
        return None
    ring = max(_corr(red, np.s_[:, :6]), _corr(red, np.s_[:, 20:]))
    if ring < 0.27:
        return None
    # Count only real pixels, not edge pixels replicated by getRectSubPix.
    cols = min(49, max(0, int((frame.shape[1]-cx)*26/d)-16))
    bar = False
    if cols >= 8:
        right = _badge_patch(frame, cx+d, cy, d, 2) if split else patch[:, 26:]
        strip = right[7:16, 3:3+cols]
        color = (cv2.inRange(strip, (0, 58, 147), (94, 160, 255)) |
                 cv2.inRange(strip, (154, 90, 0), (255, 210, 110)))
        bar = bool(np.count_nonzero(color, axis=1).max() >= 8)
    whole = _corr(red, np.s_[:, :])
    face = _corr(red, np.s_[7:20, 7:19])
    score = 0.55*whole + 0.25*face + 0.20*ring
    if bar:
        score += 0.045
    evidence = "full"
    # Notifications can obscure half the face. The bar is a bonus only;
    # unaccompanied skulls anywhere in the image are also valid.
    if whole >= 0.54 and max(face, ring) >= 0.50:
        upper = _corr(red, np.s_[:13, :])
        lower = _corr(red, np.s_[13:, :])
        partial = 0.78*max(upper, lower) + 0.22*max(face, ring) - (0 if bar else 0.025)
        if max(upper, lower) >= 0.82 and partial > score:
            score = partial
            evidence = "upper" if upper > lower else "lower"
    return Badge(cx, cy, d, round(min(1., score), 4), bar, evidence)


_native_peaks = getattr(_pair_pixels, 'red_peaks', None)


def _peaks(patches):
    if _native_peaks is not None:
        result = _native_peaks(patches, _templates)
        if result is not None:
            return result
    return _opencv_peaks(patches)


def _opencv_peaks(patches):
    """Amortize correlation setup without allowing windows across patch seams."""
    stack = patches[0] if len(patches) == 1 else np.concatenate(patches, axis=1)
    best = [(0., 0, 0, 0)] * len(patches)
    for template in _templates:
        size = len(template)
        response = cv2.matchTemplate(stack, template, cv2.TM_CCOEFF_NORMED)
        for i in range(len(patches)):
            start = i * 42
            _, value, _, (u, v) = cv2.minMaxLoc(response[:, start:start+43-size])
            if value > best[i][0]:
                best[i] = value, u, v, size
    return best


def _planes(frame):
    height, width = frame.shape[:2]
    if (_pair_pixels is not None and frame.shape[2] == 4 and frame.dtype == np.uint8
            and frame.strides[1:] == (4, 1) and not (width % 2 or height % 2)):
        planes = np.empty((3, height//2, width//2), np.uint8)
        _pair_pixels.reduce(frame, planes)
        return planes
    small = cv2.resize(frame, (width//2, height//2), interpolation=cv2.INTER_AREA)
    b, g, r = (cv2.extractChannel(small, i) for i in range(3))
    red = cv2.subtract(r, cv2.max(b, g))
    mask = cv2.bitwise_and(cv2.inRange(red, 55, 190), cv2.inRange(r, 128, 255))
    return b, red, mask


def detect(frame: np.ndarray, threshold: float = 0.79, *, planes=None) -> list[Badge]:
    """Find all visible badges without requiring a health bar or previous frame."""
    height, width = frame.shape[:2]
    if min(width, height) < 24:
        return []
    b, red, mask = _planes(frame) if planes is None else planes
    contours, _ = cv2.findContours(mask, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    scale_x, scale_y = width/red.shape[1], height/red.shape[0]
    patches, origins = [], []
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
        if 0 <= left <= red.shape[1]-side and 0 <= top <= red.shape[0]-side:
            patch = red[top:top+side, left:left+side]
        else:
            patch = cv2.getRectSubPix(red, (side, side), (left+(side-1)/2, top+(side-1)/2))
        patches.append(cv2.resize(patch, (42, 42)))
        origins.append((left, top, side))

    hits = []
    peaks = (peak for i in range(0, len(patches), 16) for peak in _peaks(patches[i:i+16]))
    for (left, top, side), (best, dx, dy, size) in zip(origins, peaks):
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
