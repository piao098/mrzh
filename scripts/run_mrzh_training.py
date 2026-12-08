"""Launch and inspect the isolated two-class fine-tune on model-training."""
from __future__ import annotations

import argparse
from pathlib import Path
from server_expand import ROOT, connect, run


BASE = "/root/shared-nvme/mrzh_expand_1000_20261209/training_20261209"
PYTHON = "/root/shared-nvme/training/.venv/bin/python"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=["start", "status"])
    args = parser.parse_args()
    client = connect()
    try:
        if args.action == "start":
            print(run(client, f"{PYTHON} -c 'import torch, ultralytics; print(torch.__version__,ultralytics.__version__,torch.cuda.get_device_name(0))'"))
            sftp = client.open_sftp()
            try:
                sftp.put(str(ROOT / "scripts/remote_train_mrzh.py"), BASE + "/train.py")
            finally:
                sftp.close()
            print(run(client, f"test ! -e '{BASE}/runs/finetune_fp32' && "
                       "python3 -c 'import subprocess; "
                       f"f=open(\"{BASE}/train.log\",\"w\"); "
                       f"p=subprocess.Popen([\"{PYTHON}\",\"{BASE}/train.py\"], "
                       "stdin=subprocess.DEVNULL,stdout=f,stderr=subprocess.STDOUT,"
                       "start_new_session=True); print(p.pid)'"))
        else:
            print(run(client, f"tail -n 20 '{BASE}/train.log' 2>/dev/null || true; "
                       f"ps -eo pid,etime,cmd | grep -F '[u]ltralytics' || true; "
                       f"ls -l '{BASE}/runs/finetune_fp32/weights' 2>/dev/null || true"))
    finally:
        client.close()


if __name__ == "__main__":
    main()
