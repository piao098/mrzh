"""Package the MRZH expansion inputs for a Linux server; videos transfer separately."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path, PureWindowsPath
from zipfile import ZIP_DEFLATED, ZipFile


ROOT = Path(__file__).resolve().parents[1]
SOURCES = ((2, "auto_fire"), (3, "auto_fire_34"), (4, "auto_fire_34"))
CODE = (
    "scripts/local_track.py", "scripts/filter_track_confidence.py",
    "scripts/review_tracks.py", "scripts/review_four.py", "scripts/merge_tracks.py",
    "python_test/core.py", "models/mrzh-fix.onnx",
)
RUN = """#!/bin/sh
set -eu
cd "$(dirname "$0")"
python3 - <<'PY'
import json
review = json.load(open('review_all.json'))
for name, numbers in [('review23.json', {2, 3}), ('review4.json', {4})]:
    data = dict(review)
    data['frames'] = [frame for frame in review['frames'] if frame['video'] in numbers]
    with open(name, 'w') as stream:
        json.dump(data, stream)
PY
./.venv/bin/python scripts/local_track.py --review review23.json --video-dir videos \\
  --output runs/expand23 --radius 4 --interval 0.0166666667 \\
  --tracking-step 0.0166666667 --min-detector-confidence 0.75 --device auto
./.venv/bin/python scripts/local_track.py --review review4.json --video-dir videos \\
  --output runs/expand4 --radius 4 --interval 0.0166666667 \\
  --tracking-step 0.0166666667 --min-detector-confidence 0.75 --device auto
./.venv/bin/python scripts/merge_tracks.py --runs runs/expand23 runs/expand4 \\
  --prior prior_strict --review review_all.json --output runs/expand1000 --target 1000
./.venv/bin/python scripts/review_tracks.py --tracks runs/expand1000/tracks.json
"""


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(4 * 1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--review", type=Path, default=Path.home() / "Desktop/review_all.json")
    parser.add_argument("--prior", type=Path, default=Path.home() / "Desktop/严格审核")
    args = parser.parse_args()
    output = args.output.resolve()
    if output.exists():
        parser.error("输出包已存在，请换一个文件名以保留旧包")
    output.parent.mkdir(parents=True, exist_ok=True)

    model = ROOT / "models/mrzh-fix.onnx"
    manifest = {
        "review_sha256": sha256(args.review),
        "prior_tracks_sha256": sha256(args.prior / "tracks.json"),
        "model_sha256": sha256(model),
        "videos": [],
        "parameters": {"radius_s": 4, "interval_s": 1 / 60,
                       "tracking_step_s": 1 / 60, "minimum_mrzh_confidence": .75,
                       "require_same_frame_detector": True, "target_photos": 1000},
    }
    with ZipFile(output, "w", compression=ZIP_DEFLATED, compresslevel=3,
                 allowZip64=True) as archive:
        for name in CODE:
            archive.write(ROOT / name, name)
        archive.write(args.review, "review_all.json")
        archive.write(args.prior / "tracks.json", "prior_strict/tracks.json")
        for image in sorted((args.prior / "images").glob("*.png")):
            archive.write(image, "prior_strict/images/" + image.name)
        for number, run in SOURCES:
            base = ROOT / "runs" / run / f"video{number:02}"
            for name in ("crops/extraction.json", "crops/candidates.csv"):
                archive.write(base / name, (base / name).relative_to(ROOT))
            for path in sorted((base / "labels/legacy").glob("*.json")):
                archive.write(path, path.relative_to(ROOT))
            extraction = json.loads((base / "crops/extraction.json").read_text(encoding="utf-8-sig"))
            video = Path(extraction["video"])
            if not video.is_file():
                raise FileNotFoundError(video)
            manifest["videos"].append({"number": number,
                                        "local": str(video),
                                        "server": "videos/" + PureWindowsPath(str(video)).name,
                                        "bytes": video.stat().st_size})
        archive.writestr("run.sh", RUN)
        archive.writestr("manifest.json", json.dumps(manifest, ensure_ascii=False, indent=2))
    with ZipFile(output) as archive:
        if archive.testzip() is not None:
            raise RuntimeError("ZIP 完整性检查失败")
    print(json.dumps({"package": str(output), "bytes": output.stat().st_size,
                      "video_bytes": sum(video["bytes"] for video in manifest["videos"]),
                      "files": len(archive.namelist())}, ensure_ascii=False))


if __name__ == "__main__":
    main()
