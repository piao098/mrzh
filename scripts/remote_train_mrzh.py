"""Train the isolated MRZH two-class candidate model."""
from ultralytics import YOLO

BASE = "/root/shared-nvme/mrzh_expand_1000_20261209/training_20261209"

YOLO(BASE + "/weights/csgo_s.pt").train(
    data=BASE + "/dataset/data.yaml", imgsz=320, epochs=35, patience=9,
    batch=32, device=0, workers=4, project=BASE + "/runs", name="finetune_fp32",
    exist_ok=False, cache=False, plots=False, seed=42, amp=False, verbose=False,
)
