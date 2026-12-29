"""YOLOv8 raw ONNX output, in the dataset's original category order."""
from pathlib import Path
import cv2
import numpy as np


ROOT = Path(__file__).resolve().parent
CLASSES = ("玉米致死性坏死病", "玉米条纹病毒病", "玉米大斑病", "健康叶片", "玉米灰斑病", "玉米北方叶斑病")
HEALTHY = 3
SIZE = 640


class Detector:
    def __init__(self, path):
        self.net = cv2.dnn.readNetFromONNX(np.frombuffer(Path(path).read_bytes(), np.uint8))
        self.net.setPreferableBackend(cv2.dnn.DNN_BACKEND_OPENCV)
        self.net.setPreferableTarget(cv2.dnn.DNN_TARGET_CPU)

    def detect(self, frame, threshold):
        h, w = frame.shape[:2]
        ratio = SIZE / max(w, h)
        nw, nh = round(w * ratio), round(h * ratio)
        x, y = (SIZE - nw) // 2, (SIZE - nh) // 2
        if ratio != 1:
            frame = cv2.resize(frame, (nw, nh))
        padded = cv2.copyMakeBorder(frame, y, SIZE - nh - y, x, SIZE - nw - x,
                                    cv2.BORDER_CONSTANT, value=(114, 114, 114))
        self.net.setInput(cv2.dnn.blobFromImage(padded, 1 / 255, swapRB=True))
        pred = self.net.forward()
        if pred.shape != (1, 10, 8400) or not np.isfinite(pred).all():
            raise ValueError("Expected six-class 640px YOLOv8 ONNX")
        candidates = pred[0].T
        candidates = candidates[candidates[:, 4:].max(axis=1) >= threshold]
        if not len(candidates):
            return []
        ids = candidates[:, 4:].argmax(axis=1)
        scores = candidates[:, 4:].max(axis=1)
        boxes = candidates[:, :4].copy()
        boxes[:, :2] -= boxes[:, 2:] / 2 + (x, y)
        boxes /= ratio
        keep = cv2.dnn.NMSBoxesBatched(boxes.tolist(), scores.tolist(), ids.tolist(),
                                      threshold - 1e-6, .45)
        result = []
        for i in keep:
            l, t, bw, bh = boxes[i]
            left, top = max(0, round(l)), max(0, round(t))
            right, bottom = min(w, round(l + bw)), min(h, round(t + bh))
            if right > left and bottom > top:
                result.append(dict(cls=int(ids[i]), score=float(scores[i]),
                                   box=[left, top, right-left, bottom-top]))
        return result


def disease(detections):
    return any(d["cls"] != HEALTHY for d in detections)
