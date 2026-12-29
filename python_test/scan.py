"""Offline red skull detector for a single image or video."""
import argparse
import csv
import json
import time
from datetime import datetime
from pathlib import Path

import cv2
import numpy as np

from .skull import detect

IMAGES = {".png", ".jpg", ".jpeg", ".bmp", ".webp"}


def read_image(path):
    image = cv2.imdecode(np.fromfile(path, dtype=np.uint8), cv2.IMREAD_COLOR)
    if image is None:
        raise ValueError(f"无法读取图片：{path}")
    return image


def save_image(path, image):
    ok, data = cv2.imencode(path.suffix, image)
    if not ok:
        raise ValueError(f"无法编码图片：{path}")
    data.tofile(path)


def mark(frame, hits):
    out = frame.copy()
    for hit in hits:
        x1, y1, x2, y2 = hit.bounds(frame.shape[1], frame.shape[0])
        cv2.rectangle(out, (x1, y1), (x2-1, y2-1), (70, 255, 80), 2)
        pt = hit.visible_point(frame.shape[1], frame.shape[0])
        cv2.drawMarker(out, pt, (0, 255, 255), cv2.MARKER_CROSS, 9, 1)
        text = f"{pt[0]},{pt[1]}  {hit.score:.2f}"
        point = (max(0, min(x1, frame.shape[1]-166)), y1-6 if y1>20 else y2+16)
        for color, size in [((0, 0, 0), 3), ((70, 255, 80), 1)]:
            cv2.putText(out, text, point, 0, .52, color, size, cv2.LINE_AA)
    return out


def scan(source, output, threshold):
    single = source.suffix.lower() in IMAGES
    cap = None if single else cv2.VideoCapture(str(source))
    fps = 1 if single else cap.get(cv2.CAP_PROP_FPS)
    total = 1 if single else int(cap.get(cv2.CAP_PROP_FRAME_COUNT))
    if not single and (not cap.isOpened() or fps <= 0):
        raise ValueError(f"无法读取视频：{source}")
    output.mkdir(parents=True, exist_ok=False)
    n = found = count = multiple = 0
    times, tiles = [], []
    print(f"输出：{output.resolve()}", flush=True)
    try:
        with (output/"positions.csv").open("w", encoding="utf-8-sig", newline="") as file:
            writer = csv.writer(file)
            writer.writerow("frame,time_s,cx,cy,x1,y1,x2,y2,score,bar,region,raw_cx,raw_cy".split(","))
            while True:
                if single:
                    frame = read_image(source)
                else:
                    ok, frame = cap.read()
                    if not ok:
                        break
                height, width = frame.shape[:2]
                start = time.perf_counter()
                hits = detect(frame, threshold)
                times.append((time.perf_counter()-start)*1000)
                for hit in hits:
                    writer.writerow([n, round(n/fps, 5), *hit.visible_point(width, height),
                                     *hit.bounds(width, height), hit.score, int(hit.bar), hit.evidence,
                                     hit.x, hit.y])
                if single:
                    save_image(output/"preview.png", mark(frame, hits))
                    print([(*h.visible_point(width, height), h.score) for h in hits])
                elif hits and len(tiles) < 24 and n >= len(tiles)*max(1, total/24):
                    h = hits[0]
                    x, y = h.visible_point(width, height)
                    tile = cv2.getRectSubPix(mark(frame, hits), (320, 180), (x+45., float(y)))
                    cv2.rectangle(tile, (0, 0), (108, 21), (0, 0, 0), -1)
                    cv2.putText(tile, f"{n/fps:.2f}s", (4, 16), 0, .5, (255, 255, 255), 1)
                    tiles.append(tile)
                n += 1
                found += bool(hits)
                multiple += len(hits)>1
                count += len(hits)
                if single:
                    break
                if n % 1000 == 0:
                    print(f"{n}/{total} 帧，累计 {count} 个图标", flush=True)
    finally:
        if cap is not None:
            cap.release()
    if not n or n+1 < total:
        raise RuntimeError(f"解码不完整：{n}/{total}")
    if tiles:
        while len(tiles) % 4:
            tiles.append(np.zeros_like(tiles[0]))
        save_image(output/"samples.jpg", np.vstack([np.hstack(tiles[i:i+4]) for i in range(0,len(tiles),4)]))
    result = dict(source=source.name, width=width, height=height, fps=None if single else fps,
                  frames=n, frames_with_hits=found, multiple=multiple, detections=count,
                  threshold=threshold, detect_ms_median=round(float(np.median(times)), 3),
                  detect_ms_p95=round(float(np.percentile(times, 95)), 3))
    (output/"summary.json").write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding="utf8")
    print(f"完成 {n} 帧，其中 {found} 帧有图标，总计 {count} 个。")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, nargs="?")
    parser.add_argument("--out", type=Path)
    parser.add_argument("--threshold", type=float, default=.79)
    args = parser.parse_args()
    if not args.source:
        from tkinter.filedialog import askopenfilename
        name = askopenfilename(title="选择要定位红色骷髅的图片或视频")
        if not name:
            return
        args.source = Path(name)
    if not args.source.is_file() or not 0 <= args.threshold <= 1:
        parser.error("请指定有效文件和 0 到 1 的匹配阈值")
    output = args.out or Path("runs/skull")/datetime.now().strftime("%Y%m%d_%H%M%S_%f")
    scan(args.source, output, args.threshold)


if __name__ == "__main__":
    main()
