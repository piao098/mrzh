"""Retrieve training inspection and final weights from model-training."""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

from server_expand import connect, run

REMOTE = "/root/shared-nvme/mrzh_expand_1000_20261209/training_20261209"
LOCAL = Path(__file__).resolve().parents[1] / "runs/training_20261209"


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    parser = argparse.ArgumentParser()
    parser.add_argument("phase", choices=["preview", "final", "status"])
    args = parser.parse_args()
    client = connect()
    try:
        if args.phase == "status":
            print(run(client, f"tail -n 12 '{REMOTE}/train.log' 2>/dev/null || true; "
                      "nvidia-smi --query-compute-apps=pid,process_name,used_gpu_memory --format=csv,noheader; "
                      f"ls -l '{REMOTE}/runs/finetune_fp32/weights' 2>/dev/null || true"))
            return
        LOCAL.mkdir(parents=True, exist_ok=True)
        files = ["dataset/head_review.jpg"] if args.phase == "preview" else [
            "runs/finetune_fp32/weights/best.pt", "runs/finetune_fp32/weights/best.onnx",
            "runs/finetune_fp32/results.csv", "dataset/provenance.json",
            "evaluation.json", "train.log"]
        sftp = client.open_sftp()
        try:
            for file in files:
                destination = LOCAL / Path(file).name
                print("download", file, flush=True)
                sftp.get(REMOTE + "/" + file, str(destination))
        finally:
            sftp.close()
    finally:
        client.close()


if __name__ == "__main__":
    main()
