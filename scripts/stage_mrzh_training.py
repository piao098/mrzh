"""Upload the isolated MRZH fine-tune inputs and build its training labels."""
from __future__ import annotations

import json
from pathlib import Path

from server_expand import ROOT, connect, run


REMOTE = "/root/shared-nvme/mrzh_expand_1000_20261209"
TRAIN = REMOTE + "/training_20261209"
DESKTOP = Path.home() / "Desktop"


def main():
    package = DESKTOP / "千张审核"
    review = json.loads((package / "seed_review.json").read_text(encoding="utf-8"))
    negatives = [f for f in review["frames"] if f["keep"] and not any(b["keep"] for b in f["boxes"])]
    client = connect()
    try:
        print(run(client, f"test -d '{REMOTE}/runs/expand1000/images' && "
                   f"test -f '{REMOTE}/models/mrzh-fix.onnx' && "
                   f"mkdir -p '{TRAIN}/negatives/images' '{TRAIN}/weights' && "
                   f"cp '{REMOTE}/runs/expand1000/seed_review.json' '{TRAIN}/seed_review.json' 2>/dev/null || true"))
        sftp = client.open_sftp()
        files = [(ROOT / "scripts/train_mrzh_data.py", f"{REMOTE}/scripts/train_mrzh_data.py"),
                 (ROOT / "models/teacher/csgo_s.pt", f"{TRAIN}/weights/csgo_s.pt"),
                 (package / "seed_review.json", f"{REMOTE}/runs/expand1000/seed_review.json")]
        for frame in negatives:
            local = DESKTOP / "审核1-4" / frame["image"]
            if not local.is_file():
                raise FileNotFoundError(local)
            files.append((local, f"{TRAIN}/negatives/{frame['image']}"))
        for local, remote in files:
            try:
                if sftp.stat(remote).st_size == local.stat().st_size:
                    print("already staged", local.name, flush=True)
                    continue
            except FileNotFoundError:
                pass
            print("upload", local.name, local.stat().st_size, flush=True)
            sftp.put(str(local), remote + ".part", confirm=True)
            sftp.posix_rename(remote + ".part", remote)
        sftp.close()
        result = run(client, f"cd '{REMOTE}' && ./.venv/bin/python scripts/train_mrzh_data.py "
                     f"--review runs/expand1000 --negative '{TRAIN}/negatives' "
                     f"--output '{TRAIN}/dataset' --head-threshold .80", timeout=600)
        print(result, flush=True)
    finally:
        client.close()


if __name__ == "__main__":
    main()
