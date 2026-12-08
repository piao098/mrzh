"""One-image local ONNX contract and finite-output check."""
from pathlib import Path

import cv2
import numpy as np
import onnxruntime as ort


def main():
    root = Path(__file__).resolve().parents[1]
    image = next((Path.home() / "Desktop/千张审核/images").glob("*.png"))
    frame = cv2.imdecode(np.fromfile(image, dtype=np.uint8), cv2.IMREAD_COLOR)
    if frame is None:
        raise RuntimeError(image)
    rgb = cv2.cvtColor(cv2.resize(frame, (320, 320)), cv2.COLOR_BGR2RGB)
    tensor = np.ascontiguousarray(rgb.transpose(2, 0, 1)[None], dtype=np.float32) / 255
    session = ort.InferenceSession(str(root / "runs/training_20261209/best.onnx"))
    result = session.run(None, {session.get_inputs()[0].name: tensor})[0]
    assert result.shape == (1, 6, 2100) and np.isfinite(result).all()
    assert session.get_modelmeta().custom_metadata_map["names"] == "{0: 'head', 1: 'body'}"
    print(image.name, result.shape, result[0, 4:6].max(axis=1))


if __name__ == "__main__":
    main()
