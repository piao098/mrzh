"""Export the fine-tuned YOLOv8 model to the existing MRZH ONNX contract."""
from pathlib import Path
from ultralytics import YOLO

BASE = Path("/root/shared-nvme/mrzh_expand_1000_20261209/training_20261209")
model = YOLO(BASE / "runs/finetune_fp32/weights/best.pt")
path = Path(model.export(format="onnx", imgsz=320, dynamic=False, simplify=False, opset=12))
assert model.names == {0: "head", 1: "body"}
print(path, model.names)
