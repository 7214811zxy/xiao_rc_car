"""Measure the deployed OpenCV model's image-level D0 trigger on held-out data."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil

import cv2
import numpy as np

from detector import Detector, HEALTHY, ROOT


def predict(model, split):
    root = ROOT / "local" / "yolo"
    samples = []
    for line in (root / (split + ".txt")).read_text().splitlines():
        path = root / line
        labels = (root / "labels" / (path.stem + ".txt")).read_text().splitlines()
        positive = any(int(s.split()[0]) != HEALTHY for s in labels)
        frame = cv2.imdecode(np.frombuffer(path.read_bytes(), np.uint8), cv2.IMREAD_COLOR)
        boxes = model.detect(frame, .1)
        score = max((b["score"] for b in boxes if b["cls"] != HEALTHY), default=0)
        samples.append((positive, score))
    return samples


def counts(samples, threshold):
    out = dict(tp=0, fp=0, tn=0, fn=0)
    for actual, score in samples:
        hit = score >= threshold
        out[("t" if hit == actual else "f") + ("p" if hit else "n")] += 1
    return out


def select(samples):
    # Minimize healthy false activations, then misses. Break ties conservatively.
    choices = []
    for percent in range(10, 96, 5):
        c = counts(samples, percent / 100)
        choices.append((c["fp"], c["fn"], -percent))
    return -min(choices)[2] / 100


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", type=Path)
    args = parser.parse_args()
    cv2.setNumThreads(6)
    model = Detector(args.model)
    val = predict(model, "val")
    for percent in range(10, 61, 5):
        print(percent, counts(val, percent / 100))
    threshold = select(val)
    summary = {"threshold": threshold, "val": counts(val, threshold),
               "sha256": hashlib.sha256(args.model.read_bytes()).hexdigest()}
    print(summary, flush=True)
    summary["test"] = counts(predict(model, "test"), threshold)
    print(summary)
    folder = ROOT / "local"
    shutil.copyfile(args.model, folder / "corn.onnx")
    (folder / "corn.json").write_text(json.dumps(summary, indent=2))
