"""Exercise the native bridge with synthetic badges, optionally replaying a recording."""
import csv
from pathlib import Path
import subprocess
import sys

import cv2
import numpy as np

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root))
from python_test.skull import _opencv_peaks, _pattern, _templates
from python_test.skull_pair import RingTrace, chest_drop, detect_pairs, live_points, ring_focus_top, torso_drop


def verify_pixels(executable):
    """Compare the optional native kernels with OpenCV on strided BGRA crops."""
    sys.path.insert(0, str(Path(executable).resolve().parent))
    try:
        import _pair_pixels as pixels
    except ImportError as exc:
        print("pixel accelerator unavailable; exercising fallback:", exc)
        return
    rng = np.random.default_rng(52)
    for n in (24, 26, 28, 30, 640, 824, 1000):
        data = rng.integers(0, 256, (n, n+32, 4), dtype=np.uint8)[:, 7:7+n]
        planes = np.empty((3, n//2, n//2), np.uint8)
        pixels.reduce(data, planes)
        b, g, r, _ = cv2.split(cv2.resize(data, (n//2, n//2), interpolation=cv2.INTER_AREA))
        red = cv2.subtract(r, cv2.max(b, g))
        mask = cv2.inRange(red, 55, 190) & cv2.inRange(r, 128, 255)
        assert np.array_equal(planes, (b, red, mask)), n
    for d in range(1, 231, 2):
        sample = data[:d+1, :3*d+1]
        patch = np.empty((d, 3*d, 3), np.uint8)
        pixels.half_pixel(sample, patch)
        bgr = cv2.cvtColor(sample, cv2.COLOR_BGRA2BGR)
        assert np.array_equal(patch, cv2.getRectSubPix(bgr, (3*d, d), (3*d/2, d/2))), d
    print("pixel accelerator passed: 7 reductions, 115 half-pixel samples")
    verify_peaks(pixels, rng)


def verify_peaks(pixels, rng):
    # All scales, both boundaries and high-contrast backgrounds. These also
    # exercise the padded tail where fewer than four origins remain.
    patches = [np.full((42,42), 255, np.uint8)]
    for t in _templates:
        n = len(t)
        for x,y in ((0,0),(42-n,42-n),(3,7)):
            patch = rng.integers(0,256,(42,42),dtype=np.uint8)
            patch[y:y+n,x:x+n] = t
            patches.append(patch)
    actual = pixels.red_peaks(patches,_templates)
    if actual is None:
        assert pixels.red_peaks([], _templates) is None, "unexpected fallback on exact matches"
        print("native peak search unavailable; retaining OpenCV")
        return
    expected = _opencv_peaks(patches)
    assert len(actual)==len(expected)==16
    for a,b in zip(actual,expected):
        assert a[1:]==b[1:] and abs(a[0]-b[0])<1e-5, (a,b)
    # Repeating rows produce tied vertical placements, so OpenCV must decide.
    repeated = np.tile(_pattern.mean(axis=0).astype(np.uint8), (42,2))[:,:42].copy()
    assert _opencv_peaks([repeated])[0][0] >= .52
    assert pixels.red_peaks([repeated],_templates) is None
    print("native red peaks passed: constant, all scales, edge positions and ties")


def badges(x, y, blue=True):
    image = np.full((640, 640, 4), 60, np.uint8)
    image[:, :, 3] = 255
    shape = cv2.resize(_pattern, (72, 72))
    image[y-36:y+36, x-136:x-64, 2] += shape
    if blue:
        image[y-36:y+36, x+64:x+136, 0] += shape//2
    return image


def replay(proc, image):
    proc.stdin.write(image.tobytes())
    proc.stdin.flush()
    count, x, y, dx, dy, ms = proc.stdout.readline().decode().strip().split(",")
    return int(count), int(x), int(y), int(dx), int(dy), float(ms)


def verify(proc):
    assert round(torso_drop(200,1440)) == 52
    assert round(torso_drop(150,1080)) == 39
    assert np.all(np.diff([torso_drop(d,1440) for d in range(150,501)]) > 0)
    for x, y, blue in [(320,268,True),(360,300,True),(360,300,False),(280,220,True),(320,600,True)]:
        image = badges(x,y,blue)
        count, px, py, dx, dy, _ = replay(proc,image)
        reference = detect_pairs(cv2.cvtColor(image, cv2.COLOR_BGRA2BGR), .79, .64,
                                 screen_height=1440, focus_size=640)
        assert count == len(reference), (count, reference)
        if reference:
            assert (px, py) == (reference[0].torso_x, reference[0].torso_y)
        if not blue or y+52 >= 640:
            assert (count,px,py,dx,dy)==(0,-1,-1,0,0)
        else:
            assert (count,px,py)==(1,x,y+52), (count,px,py)
            assert np.sign([dx,dy]).tolist()==np.sign([px-320,py-320]).tolist()
    print("pair replay passed: center, motion signs, missing blue, reacquire, out-of-frame")


def verify_rings(proc):
    def draw(image, x, y, radius, colour):
        for k, ink in [(1.1, (10, 5, 4)), (1, colour), (.68, (10, 5, 4)), (.27, colour)]:
            cv2.circle(image, (x, y), round(k*radius), ink, -1)

    assert round(chest_drop(150, 1080)) == 33
    assert [round(chest_drop(g, 1440)) for g in (396, 398, 400, 401)] == [134, 147, 160, 161]
    assert round(chest_drop(300, 1080)) == 120
    for gap, radius, drop in [(180, 28, 37), (400, 63, 160)]:
        image = np.full((640, 640, 4), 60, np.uint8)
        x, y = 320-gap//2, 240
        draw(image, x, y, radius, (162, 0, 255))
        cv2.circle(image, (x+round(.83*radius), y), round(.19*radius), (210, 140, 80), -1)
        draw(image, x+gap, y+45, radius, (179, 255, 0))
        assert replay(proc, image)[0] == 0, "cross-row match"
        image[:, 320:] = 60
        draw(image, x+gap, y, radius, (179, 255, 0))
        result = replay(proc, image)
        pairs = detect_pairs(cv2.cvtColor(image, cv2.COLOR_BGRA2BGR), screen_height=1440)
        assert len(pairs) == 1 and pairs[0].red.evidence == "ring", pairs
        assert result[:3] == (1, pairs[0].torso_x, pairs[0].torso_y), result
        assert abs(result[1]-320) <= 1 and abs(result[2]-y-drop) <= 2, result
        # The same high chest point is allowed only for near rings, including rechecks.
        args = (1280, 1280, 1440, .79, .64, 512, 360)
        trace = RingTrace()
        for dy in (-192, -296, -304, 188):
            frame = np.full((1280, 1280, 4), 60, np.uint8)
            row = 640 + dy - drop
            draw(frame, 640-gap//2, row, radius, (162, 0, 255))
            draw(frame, 640+gap//2, row, radius, (179, 255, 0))
            trace.reset()
            inside = gap == 400 and -300 <= dy < 180
            assert bool(trace(frame, *args, 0)[0]) == inside, (gap, dy)
            if inside:
                cv2.circle(frame, (640-gap//2, row), 22, (60, 60, 60), -1)
                assert trace(frame, *args, 10)[7] == 2, "near upper margin lost on recheck"
        if gap == 180:
            clean = image.copy()
            draw(clean, x, y, radius, (162, 0, 255))
            covered = clean.copy()
            cv2.circle(covered, (x, y), 10, (60, 60, 60), -1)
            args = (640, 640, 1440, .79, .64, 640, 640)
            trace = RingTrace()
            assert not trace(covered, *args, 0)[0]
            assert trace(clean, *args, 1)[0]
            recovered = trace(covered, *args, 295)
            assert recovered[7] == 2 and recovered[8] >= 12, recovered
            assert not trace(covered, *args, 301)[0], "recovery extended the anchor"
            assert replay(proc, clean)[0] == 1
            assert replay(proc, covered)[:3] == (1, *recovered[0][0][:2])
            for half in (slice(None, 320), slice(320, None)):
                single = covered.copy()
                single[:, half] = 60
                assert not replay(proc, single)[0], "missing ring"
            overlap = np.full_like(covered, 60)
            for offset in (-45, 45):
                overlap[y+offset-34:y+offset+34] = covered[y-34:y+34]
            trace(clean, *args, 400)
            assert not trace(overlap, *args, 410)[0], "ambiguous pair"
            trace.reset()
            assert not trace(covered, *args, 420)[0]
        cv2.circle(image, (x, y), radius, (162, 0, 255), -1)
        assert replay(proc, image)[0] == 0, "solid disc match"
    print("ring replay passed: shield, row, scale, solid disc, occlusion, missing, ambiguity, expiry")


def verify_margin(proc):
    def close(x,y):
        image=np.full((1000,1000,4),60,np.uint8)
        shape=cv2.resize(_pattern,(154,154))
        badge_y=y-round(torso_drop(444,1440))
        for u,c in [(x-222,2),(x+222,0)]:
            x0,x1=max(0,u-77),min(image.shape[1],u+77)
            y0,y1=max(0,badge_y-77),min(image.shape[0],badge_y+77)
            if x0<x1 and y0<y1:
                image[y0:y1,x0:x1,c]+=shape[y0-(badge_y-77):y1-(badge_y-77),
                                            x0-(u-77):x1-(u-77)] if c==2 else \
                    (shape[y0-(badge_y-77):y1-(badge_y-77),x0-(u-77):x1-(u-77)]//2)
        return image
    # A torso point 190 px off center is inside the ~392 px focus square.
    # Its blue icon would be clipped by the previous 640x640 center crop.
    image=close(690,500)
    count,x,y,dx,dy,_=replay(proc,image)
    assert count==1 and abs(x-690)<=2 and abs(y-500)<=3 and dx>0 and dy==0, (count,x,y,dx,dy)
    legacy=image[180:820,180:820].copy()
    assert not live_points(legacy,640,640,1440,.79,.64,640)
    for x,y in [(697,500),(303,500),(500,303),(500,697)]:
        outside=close(x,y)
        assert len(detect_pairs(cv2.cvtColor(outside,cv2.COLOR_BGRA2BGR),
                                .79,.64,screen_height=1440)) == 1
        # Keep the full frame for matching, but reject torso points outside
        # the centered focus square in the context replay process.
        assert replay(proc,outside)[:5] == (0,-1,-1,0,0)
    print("pair capture passed: 1000px crop recovers near-edge pair; legacy 640 misses; focus bounds enforced")


def verify_wide(proc, steady=False):
    # Place the two badges outside the torso bounds at the upper corners.
    w,h=(256,180) if steady else (320,384)
    for x,y,inside in [(640-w,640-h,True),(638+w,638+h,True),(638-w,640,False),
                       (640+w,640,False),(640,638-h,False),(640,640+h,False)]:
        image = np.full((1280,1280,4),60,np.uint8)
        bar = y-round(torso_drop(200,1440))
        image[bar-100:bar+100,x-160:x+160] = badges(320,320)[220:420,160:480]
        points = live_points(image,1280,1280,1440,.79,.64)
        assert [p[:2] for p in points] == [(x,y)], (x,y,points)
        assert replay(proc,image)[0] == int(inside), (x,y,inside)
    print(f"capture passed: {2*w}x{2*h} torso corners and all four limits")


def video(proc, path, output, context=False):
    cap = cv2.VideoCapture(path)
    assert cap.isOpened() and int(cap.get(4)) == 1440 and int(cap.get(3)) == 2560
    rows = []
    trace = RingTrace()
    try:
        focus = max(1,1000-2*304) if context else 640
        capture_width = capture_height = 1000 if context else 640
        focus_left, focus_top = (capture_width-focus)//2, (capture_height-focus)//2
        crop_x, crop_y = (2560-capture_width)//2, (1440-capture_height)//2
        for start in (1920, 6420, 6540, 6660, 7560, 9450, 9720):
            cap.set(cv2.CAP_PROP_POS_FRAMES,start)
            for n in range(start,start+120):
                ok, frame = cap.read()
                assert ok and round(cap.get(cv2.CAP_PROP_POS_FRAMES)) == n+1
                image = cv2.cvtColor(frame[crop_y:crop_y+capture_height,
                                           crop_x:crop_x+capture_width],cv2.COLOR_BGR2BGRA)
                result = replay(proc,image)
                expected = trace(image,capture_width,capture_height,1440,.79,.64,focus,focus)[0]
                assert result[0] == len(expected), (n,result,expected)
                if result[1] >= 0:
                    assert result[1:3] in [(p[0],p[1]) for p in expected]
                    assert focus_left <= result[1] < focus_left+focus
                    point = next(p for p in expected if p[:2] == result[1:3])
                    upper = ring_focus_top(focus_top, point[5]-point[3], 1440) if point[-1] else focus_top
                    assert upper <= result[2] < focus_top+focus
                else:
                    assert result[3:5] == (0,0)
                rows.append((n,*result,max((p[5]-p[3] for p in expected), default=0)))
    finally:
        cap.release()
    with Path(output).open("x",encoding="utf-8-sig",newline="") as file:
        writer=csv.writer(file)
        writer.writerow(("frame","pairs","x","y","sim_x","sim_y_before_scale","ms","max_gap"))
        writer.writerows(rows)
    print("frames",len(rows),"pairs",sum(r[1] for r in rows),"locked",sum(r[2]>=0 for r in rows),
          "time p50/p95 ms",np.percentile([r[-2] for r in rows],[50,95]))


if __name__ == "__main__":
    verify_pixels(sys.argv[1])
    for mode in ("--wide", "--steady"):
        cmd=[sys.argv[1],mode]+(["--check-camera"] if mode=="--steady" else [])
        with subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=subprocess.PIPE,cwd=root) as process:
            verify_wide(process, mode == "--steady")
            process.stdin.close()
            assert process.wait(timeout=15) == 0
    for context in (False,True):
        command=[sys.argv[1]] + (["--context"] if context else [])
        with subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,cwd=root) as process:
            (verify_margin if context else verify)(process)
            if not context:
                verify_rings(process)
            if len(sys.argv) == 4:
                output=Path(sys.argv[3])
                if context:
                    output=output.with_stem(output.stem+"_wide")
                video(process,sys.argv[2],output,context)
            process.stdin.close()
            assert process.wait(timeout=15) == 0
