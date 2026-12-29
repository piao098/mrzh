"""Prepare, review and train an isolated, single-class skull detector."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil

from .scan import IMAGES, read_image, save_image
from .skull import detect


def digest(file):
    return hashlib.sha256(file.read_bytes()).hexdigest()


def dump(path, obj):
    path.write_text(json.dumps(obj, ensure_ascii=False, indent=2), encoding="utf8")


def prepare(folder, output):
    paths = sorted(p for p in folder.rglob("*") if p.suffix.lower() in IMAGES and p.is_file())
    if not paths:
        raise ValueError("目录里没有图片")
    output.mkdir(parents=True, exist_ok=False)
    (output/"images").mkdir()
    records, seen = [], set()
    for path in paths:
        image = read_image(path)
        height, width = image.shape[:2]
        key = hashlib.sha256(image.tobytes()).hexdigest()
        if key in seen:
            continue
        seen.add(key)
        relative = path.relative_to(folder)
        split = relative.parts[0].lower()
        if split not in ("train", "val"):
            split = None
        copy = output/"images"/f"{key}.png"
        save_image(copy, image)
        candidates = [list(h.bounds(width, height)) for h in detect(image) if h.score > .87]
        records.append(dict(id=key, src=f"images/{copy.name}", name=relative.as_posix(),
                            sha256=digest(copy), w=width, h=height, boxes=candidates, split=split))
    # A contiguous tail is preferable to randomly splitting adjacent frames.
    for i, record in enumerate(records):
        if not record["split"]:
            record["split"] = "val" if i >= len(records)-max(1, round(.2*len(records))) else "train"
    dump(output/"index.json", records)
    payload = json.dumps(dict(batch=digest(output/"index.json"), items=records), ensure_ascii=False)
    template = Path(__file__).with_name("review.html").read_text(encoding="utf8")
    (output/"review.html").write_text(template.replace("__DATA__", payload.replace("<", "\\u003c")), encoding="utf8")
    print(f"{len(records)} 张去重图片，打开 {output/'review.html'} 复核所有图标")


def dataset(batch, decisions, out):
    manifest = batch/"index.json"
    records = json.loads(manifest.read_text(encoding="utf8"))
    review = json.loads(decisions.read_text(encoding="utf8"))
    if review.get("batch") != digest(manifest):
        raise ValueError("复核结果与本批图片不匹配")
    accepted = review["confirmed"]
    if set(accepted) - {r["id"] for r in records}:
        raise ValueError("复核结果包含未知图片")
    counts = {"train": 0, "val": 0}
    entries = []
    for row in records:
        if row["id"] not in accepted:
            continue
        boxes = accepted[row["id"]]
        src = batch/row["src"]
        if digest(src) != row["sha256"]:
            raise ValueError(f"图片内容已改变：{src}")
        w, h = row["w"], row["h"]
        labels = []
        if not isinstance(boxes, list):
            raise ValueError("每张已确认图片须提供框列表，空列表表示明确确认无图标")
        for x1, y1, x2, y2 in boxes:
            if not (0 <= x1 < x2 <= w and 0 <= y1 < y2 <= h):
                raise ValueError(f"越界标注：{row['name']}")
            labels.append(f"0 {(x1+x2)/(2*w):.8f} {(y1+y2)/(2*h):.8f} {(x2-x1)/w:.8f} {(y2-y1)/h:.8f}\n")
        counts[row["split"]] += len(labels)
        entries.append((src, row["split"], labels))
    if not all(counts.values()):
        raise ValueError("训练集和验证集各需至少一张已确认含图标的图片")
    out.mkdir(parents=True, exist_ok=False)
    for split in counts:
        for sub in ("images", "labels"):
            (out/sub/split).mkdir(parents=True)
    for src, split, labels in entries:
        shutil.copyfile(src, out/"images"/split/src.name)
        (out/"labels"/split/(src.stem+".txt")).write_text("".join(labels), encoding="utf8")
    shutil.copyfile(decisions, out/"confirmed.json")
    shutil.copyfile(manifest, out/"index.json")
    # JSON is a valid YAML mapping, including Windows paths and Unicode.
    dump(out/"data.yaml", {"path": out.resolve().as_posix(), "train": "images/train",
                           "val": "images/val", "names": ["skull"]})
    print(f"已确认 {len(entries)} 张，图标数：{counts}")
    return out.resolve()/"data.yaml"


def train(data, output, weights, epochs, size, device, batch_size):
    os.environ.setdefault("YOLO_CONFIG_DIR", str(output.resolve()/"settings"))
    Path(os.environ["YOLO_CONFIG_DIR"]).mkdir(parents=True, exist_ok=True)
    os.environ.setdefault("YOLO_OFFLINE", "true")
    os.environ.setdefault("YOLO_AUTOINSTALL", "false")
    from ultralytics import YOLO

    if not weights.is_file():
        raise FileNotFoundError(weights)
    model = YOLO(str(weights))
    model.train(data=str(data), epochs=epochs, imgsz=size, device=device, batch=batch_size,
                project=str(output.resolve()), name="fit", workers=0, seed=42, plots=False,
                amp=False, cache=False, mosaic=0., fliplr=0., hsv_h=.003, scale=.25, verbose=False)
    candidate = YOLO(str(model.trainer.best))
    if candidate.names != {0: "skull"}:
        raise ValueError(candidate.names)
    path = candidate.export(format="onnx", imgsz=size, dynamic=False, simplify=False, opset=17, device="cpu")
    print(f"已导出单类模型：{path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="mode", required=True)
    prep = modes.add_parser("prepare")
    prep.add_argument("images", type=Path)
    prep.add_argument("out", type=Path)
    fit = modes.add_parser("train")
    fit.add_argument("review", type=Path)
    fit.add_argument("confirmed", type=Path)
    fit.add_argument("out", type=Path)
    fit.add_argument("--weights", type=Path, default=Path("models/teacher/csgo_n.pt"))
    fit.add_argument("--epochs", type=int, default=40)
    fit.add_argument("--size", type=int, default=960)
    fit.add_argument("--device", default="0")
    fit.add_argument("--batch", type=int, default=4)
    args = parser.parse_args()
    if args.mode == "prepare":
        prepare(args.images, args.out)
    else:
        if args.out.exists():
            parser.error("请指定新输出目录，保留已有训练记录")
        data = dataset(args.review, args.confirmed, args.out/"dataset")
        train(data, args.out, args.weights, args.epochs, args.size, args.device, args.batch)


if __name__ == "__main__":
    main()
