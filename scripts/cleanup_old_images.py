"""Remove only MRZH's prior generated pictures and four superseded review ZIPs."""
from __future__ import annotations

import argparse
import json
import shutil
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
DESKTOP = Path.home() / "Desktop"
CURRENT = DESKTOP / "千张审核"
OLD_REVIEWS = ("审核1-4", "严格审核", "连续追踪审核", "连续追踪审核075")
EXTENSIONS = {".png", ".jpg", ".jpeg", ".bmp", ".webp"}
EXCLUDED_RUNS = {"training_20261209"}
ARCHIVES = tuple(DESKTOP / (name + ".zip") for name in OLD_REVIEWS)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    if not (CURRENT / "tracks.json").is_file() or not (CURRENT / "images").is_dir():
        raise RuntimeError("The current review set is missing")
    original = json.loads((CURRENT / "seed_review.json").read_text(encoding="utf-8"))
    negatives = [f for f in original["frames"] if f["keep"] and not any(b["keep"] for b in f["boxes"])]
    backup = ROOT / "runs/training_20261209/negatives"
    for frame in negatives:
        source = DESKTOP / "审核1-4" / frame["image"]
        target = backup / Path(frame["image"]).name
        if args.apply:
            backup.mkdir(parents=True, exist_ok=True)
            if not target.is_file():
                shutil.copy2(source, target)
        elif not source.is_file() and not target.is_file():
            raise FileNotFoundError(source)
    roots = [d for d in (ROOT / "runs").iterdir() if d.is_dir() and d.name not in EXCLUDED_RUNS]
    roots += [DESKTOP / name for name in OLD_REVIEWS]
    files = [p for d in roots if d.is_dir() for p in d.rglob("*")
             if p.is_file() and p.suffix.lower() in EXTENSIONS]
    files += [p for p in ARCHIVES if p.is_file()]
    manifest = {"files": [str(p) for p in files], "count": len(files),
                "bytes": sum(p.stat().st_size for p in files),
                "kept": [str(CURRENT), str(DESKTOP / "千张审核.zip"), str(backup)]}
    manifest_path = ROOT / "runs/training_20261209/cleanup_manifest.json"
    if args.apply:
        manifest_path.parent.mkdir(parents=True, exist_ok=True)
        manifest_path.write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding="utf-8")
        for p in files:
            p.unlink()
    print(json.dumps({"count": manifest["count"], "GB": round(manifest["bytes"] / 1e9, 2),
                      "applied": args.apply, "manifest": str(manifest_path)}, ensure_ascii=False))


if __name__ == "__main__":
    main()
