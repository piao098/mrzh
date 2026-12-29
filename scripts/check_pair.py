"""Exercise the native bridge with synthetic badges, optionally replaying a recording."""
import csv
from pathlib import Path
import subprocess
import sys

import cv2
import numpy as np

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root))
from python_test.skull import _pattern
from python_test.skull_pair import live_points, torso_drop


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
    assert round(torso_drop(200,1440)) == 46
    assert round(torso_drop(150,1080)) == 34
    for x, y, blue in [(320,274,True),(360,300,True),(360,300,False),(280,220,True),(320,600,True)]:
        image = badges(x,y,blue)
        count, px, py, dx, dy, _ = replay(proc,image)
        if not blue or y+46 >= 640:
            assert (count,px,py,dx,dy)==(0,-1,-1,0,0)
        else:
            assert (count,px,py)==(1,x,y+46), (count,px,py)
            assert np.sign([dx,dy]).tolist()==np.sign([px-320,py-320]).tolist()
    print("pair replay passed: center, motion signs, missing blue, reacquire, out-of-frame")


def video(proc, path, output):
    cap = cv2.VideoCapture(path)
    assert cap.isOpened() and int(cap.get(4)) == 1440 and int(cap.get(3)) == 2560
    rows = []
    try:
        for start in (1920, 6420, 9450):
            cap.set(cv2.CAP_PROP_POS_FRAMES,start)
            for n in range(start,start+120):
                ok, frame = cap.read()
                assert ok and round(cap.get(cv2.CAP_PROP_POS_FRAMES)) == n+1
                image = cv2.cvtColor(frame[400:1040,960:1600],cv2.COLOR_BGR2BGRA)
                result = replay(proc,image)
                expected = live_points(image,640,640,1440,.79,.64)
                assert result[0] == len(expected), (n,result,expected)
                if result[1] >= 0:
                    assert result[1:3] in [p[:2] for p in expected]
                else:
                    assert result[3:5] == (0,0)
                rows.append((n,*result))
    finally:
        cap.release()
    with Path(output).open("x",encoding="utf-8-sig",newline="") as file:
        writer=csv.writer(file)
        writer.writerow(("frame","pairs","x","y","sim_x","sim_y_before_scale","ms"))
        writer.writerows(rows)
    print("frames",len(rows),"pairs",sum(r[1] for r in rows),"locked",sum(r[2]>=0 for r in rows),
          "time p50/p95 ms",np.percentile([r[-1] for r in rows],[50,95]))


if __name__ == "__main__":
    with subprocess.Popen([sys.argv[1]],stdin=subprocess.PIPE,stdout=subprocess.PIPE,cwd=root) as process:
        verify(process)
        if len(sys.argv) == 4:
            video(process,sys.argv[2],sys.argv[3])
        process.stdin.close()
        assert process.wait(timeout=15) == 0
