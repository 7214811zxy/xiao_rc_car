"""Train YOLOv8n, evaluate its best checkpoint and export a fixed CPU graph."""
import argparse
import json
import os
from pathlib import Path

LOCAL = Path(__file__).resolve().parent / "local"
(LOCAL / "train-config").mkdir(parents=True, exist_ok=True)
os.environ["YOLO_CONFIG_DIR"] = str(LOCAL / "train-config")
os.environ["YOLO_OFFLINE"] = "true"
os.environ["YOLO_AUTOINSTALL"] = "false"
os.environ["OMP_NUM_THREADS"] = "2"


def main():
    from ultralytics import YOLO, settings
    import torch

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--epochs", type=int, default=32)
    parser.add_argument("--size", type=int, default=640)
    parser.add_argument("--batch", type=int, default=24)
    parser.add_argument("--workers", type=int, default=4)
    parser.add_argument("--evaluate", type=Path, help="only evaluate/export this checkpoint")
    args = parser.parse_args()
    settings.update({"sync": False, "wandb": False, "comet": False, "mlflow": False})
    data = str(LOCAL / "yolo" / "data.yaml")
    best = args.evaluate.resolve() if args.evaluate else None
    os.chdir(LOCAL)
    if not best:
        print("CUDA:", torch.cuda.get_device_name(0), torch.version.cuda)
        model = YOLO("yolov8n.pt")
        model.train(data=data, epochs=args.epochs, batch=args.batch, device=0,
                    workers=args.workers, imgsz=args.size, amp=True, seed=42, patience=8,
                    close_mosaic=4, project=str(LOCAL / "runs"), name="corn",
                    plots=False, save=True, cache=False, verbose=False)
        best = model.trainer.best
    model = YOLO(best)
    metrics = model.val(data=data, split="test", device=0, batch=args.batch,
                        imgsz=640, rect=False, workers=args.workers, plots=False,
                        project=str(best.parent.parent), name="test")
    report = {"names": model.names, "metrics": metrics.results_dict,
              "per_class": metrics.box.all_ap.tolist()}
    (best.parent / "test.json").write_text(json.dumps(report, indent=2))
    model.export(format="onnx", imgsz=640, opset=12, dynamic=False, simplify=False,
                 half=False, nms=False, device="cpu")


if __name__ == "__main__":
    main()
