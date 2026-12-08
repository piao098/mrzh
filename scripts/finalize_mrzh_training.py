"""Run ONNX export and held-out evaluation on model-training."""
from pathlib import Path
import sys
from server_expand import ROOT, connect, run

BASE = "/root/shared-nvme/mrzh_expand_1000_20261209"
TRAIN = BASE + "/training_20261209"
PYTHON = "/root/shared-nvme/training/.venv/bin/python"
INFERENCE = BASE + "/.venv/bin/python"


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    client = connect()
    try:
        sftp = client.open_sftp()
        try:
            for script in ("export_mrzh_model.py", "evaluate_mrzh.py"):
                sftp.put(str(ROOT / "scripts" / script), TRAIN + "/" + script)
        finally:
            sftp.close()
        print(run(client, f"cd '{BASE}' && {PYTHON} '{TRAIN}/export_mrzh_model.py'", timeout=300))
        print(run(client, f"cd '{BASE}' && {INFERENCE} '{TRAIN}/evaluate_mrzh.py' "
                  f"--data '{TRAIN}/dataset' --baseline '{BASE}/models/mrzh-fix.onnx' "
                  f"--candidate '{TRAIN}/runs/finetune_fp32/weights/best.onnx' "
                  f"> '{TRAIN}/evaluation.json' && cat '{TRAIN}/evaluation.json'", timeout=300))
    finally:
        client.close()


if __name__ == "__main__":
    main()
