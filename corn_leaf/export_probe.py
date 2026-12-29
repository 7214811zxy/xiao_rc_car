"""Export random weights for timing only. Never train or load a checkpoint."""

import os
from pathlib import Path

LOCAL = Path(__file__).resolve().parent / "local"
(LOCAL / "config").mkdir(parents=True, exist_ok=True)
os.environ["YOLO_CONFIG_DIR"] = str(LOCAL / "config")
os.environ["YOLO_OFFLINE"] = "true"
os.environ["YOLO_AUTOINSTALL"] = "false"

import torch
from ultralytics.nn.tasks import DetectionModel


def main():
    torch.manual_seed(0)
    model = DetectionModel("yolov8n.yaml", nc=6, verbose=False).eval().fuse()
    head = model.model[-1]
    head.export = True
    head.format = "onnx"
    sample = torch.zeros(1, 3, 640, 640)
    path = LOCAL / "untrained-probe.onnx"
    with torch.no_grad():
        model(sample)  # Fix anchor shapes for static export.
        torch.onnx.export(model, sample, str(path), opset_version=12, dynamo=False,
                          input_names=["images"], output_names=["output0"])
    print(f"Timing only, no trained weights: {path}")


if __name__ == "__main__":
    main()
