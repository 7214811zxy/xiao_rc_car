"""Local browser UI for XIAO corn leaf detection. Starts with D0 disabled."""
import argparse
import hashlib
from http.client import HTTPException
import json
from contextlib import closing
import sys
from threading import Lock, Thread
from time import monotonic, sleep
import webbrowser

import cv2
import numpy as np
from flask import Flask, Response, abort, request, send_file
from waitress import create_server

import device
from detector import CLASSES, Detector, ROOT, disease
from probe import decode


LOCAL = ROOT / "local"
ERRORS = (OSError, ValueError, HTTPException, cv2.error, KeyError, TypeError)


def settings_ok(hold, threshold):
    return (type(hold) is int and 100 <= hold <= 60000 and hold % 100 == 0
            and type(threshold) is int and 10 <= threshold <= 95)


class Camera:
    def __init__(self, demo=False):
        LOCAL.mkdir(exist_ok=True)
        weights = LOCAL if (LOCAL / "corn.onnx").exists() else ROOT / "models"
        meta = json.loads((weights / "corn.json").read_text())
        model = weights / "corn.onnx"
        if hashlib.sha256(model.read_bytes()).hexdigest() != meta["sha256"]:
            raise ValueError("模型和配置不匹配")
        self.detector = Detector(model)
        self.demo = demo
        self.settings = LOCAL / "preferences.json"
        self.hold, self.threshold = 1000, round(meta["threshold"] * 100)
        if self.settings.exists():
            prefs = json.loads(self.settings.read_text())
            if settings_ok(prefs.get("hold"), prefs.get("threshold")):
                self.hold, self.threshold = prefs["hold"], prefs["threshold"]
        self.lock = Lock()
        self.latest = self.result = None
        self.error = "正在连接 XIAO"
        self.enabled = False
        self.deadline = self.last_visit = 0
        self.warning = ""
        self.version = 0

    def start(self):
        for target in (self.capture, self.infer):
            Thread(target=target, daemon=True).start()

    def samples(self):
        files = sorted((LOCAL / "images").glob("*.jpg"))
        if not files:
            raise ValueError("缺少本地样本")
        n = 0
        while True:
            data = files[(n // 20) % len(files)].read_bytes()
            frame = cv2.imdecode(np.frombuffer(data, np.uint8), cv2.IMREAD_COLOR)
            frame = cv2.resize(frame, (640, 640))[80:560]
            jpeg = cv2.imencode(".jpg", frame)[1].tobytes()
            n += 1
            yield 0, n, jpeg, monotonic()
            sleep(.1)

    def capture(self):
        while True:
            if monotonic() - self.last_visit > 5:
                sleep(.15)
                continue
            try:
                with closing(self.samples() if self.demo else device.frames()) as source:
                    for item in source:
                        if monotonic() - self.last_visit > 5:
                            with self.lock:
                                self.latest = self.result = None
                                self.enabled = False
                                self.error = "正在连接相机"
                            break
                        self.latest = item  # only one immutable packet crosses threads
            except ERRORS as exc:
                self.latest = None
                with self.lock:
                    self.enabled = False
                    self.result = None
                    self.error = str(exc) if isinstance(exc, ValueError) else "等待 XIAO-Camera 视频"
                sleep(1)

    def infer(self):
        previous = None
        count, fps, started = 0, 0, monotonic()
        while True:
            item = self.latest
            if item is None or item is previous:
                sleep(.05 if item is None else .005)
                continue
            previous = item
            sid, seq, jpeg, received = item
            with self.lock:
                version, threshold = self.version, self.threshold
            try:
                t = monotonic()
                boxes = self.detector.detect(decode(jpeg), threshold / 100)
                now = monotonic()
                count += 1
                if now - started >= 1:
                    fps = round(count / (now - started), 1)
                    count, started = 0, now
                with self.lock:
                    if (not self.latest or self.latest[0] != sid or version != self.version
                            or now - received > .65):
                        continue
                    if now - self.last_visit > 2:
                        self.enabled = False
                    if self.enabled and disease(boxes) and not self.demo:
                        remaining = device.output(sid, seq, self.hold)
                        self.deadline = monotonic() + remaining / 1000
                        self.warning = ""
                    self.result = (received, jpeg, dict(boxes=boxes, fps=fps, seq=seq,
                                                       ms=round(1000 * (now - t))))
                    self.error = ""
            except ERRORS as exc:
                with self.lock:
                    self.enabled = False
                    self.warning = "输出已停用，请检查连接：" + str(exc)[:100]

    def configure(self, body):
        with self.lock:
            if body.get("reset") is True:
                self.enabled = False
                self.version += 1
                if not self.latest or self.demo:
                    return False
                try:
                    device.output(self.latest[0])
                except ERRORS:
                    self.warning = "复位未确认，等待板端自动计时结束"
                    return False
                self.deadline = 0
                self.warning = ""
                return True
            if "enable" in body:
                if type(body["enable"]) is not bool:
                    return False
                if body["enable"] and (self.demo or not self.live()):
                    return False
                self.enabled = body["enable"]
                self.warning = ""
            else:
                hold, threshold = body.get("hold"), body.get("threshold")
                if not settings_ok(hold, threshold):
                    return False
                tmp = self.settings.with_suffix(".tmp")
                tmp.write_text(json.dumps(dict(hold=hold, threshold=threshold)))
                tmp.replace(self.settings)
                self.hold, self.threshold = hold, threshold
            self.version += 1
            return True

    def live(self):
        return self.latest is not None and self.result is not None and monotonic() - self.result[0] < 1

    def snapshot(self):
        with self.lock:
            now = monotonic()
            if now - self.last_visit > 2 or not self.live():
                self.enabled = False
            self.last_visit = now
            status = dict(demo=self.demo, enabled=self.enabled, hold=self.hold,
                          threshold=self.threshold, warning=self.warning, names=CLASSES,
                          remaining=max(0, round(1000 * (self.deadline - now))))
            if not self.live():
                return b"", dict(status, error=self.error or "画面超时，正在重连")
            _, jpeg, meta = self.result
            return jpeg, dict(status, **meta)


def create_app(camera, port):
    app = Flask(__name__, static_folder=None)

    @app.before_request
    def local_only():
        if request.host != f"127.0.0.1:{port}":
            abort(403)
        if request.path.startswith("/api/") and request.headers.get("X-Corn-App") != "1":
            abort(403)

    @app.get("/")
    def index():
        return send_file(ROOT / "index.html", max_age=0)

    @app.get("/api/frame")
    def frame():
        jpeg, status = camera.snapshot()
        return Response(jpeg, mimetype="image/jpeg",
                        headers={"Cache-Control": "no-store", "X-Status": json.dumps(status)})

    @app.post("/api/settings")
    def settings():
        body = request.get_json()
        if not isinstance(body, dict) or not camera.configure(body):
            abort(409)
        return {"ok": True}

    return app


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--demo", action="store_true", help="offline dataset preview, output blocked")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--no-browser", action="store_true")
    args = parser.parse_args()
    cv2.setNumThreads(6)
    camera = Camera(args.demo)
    camera.start()
    url = f"http://127.0.0.1:{args.port}/"
    print(url, flush=True)
    from urllib.request import urlopen
    try:
        server = create_server(create_app(camera, args.port), host="127.0.0.1", port=args.port, threads=4)
    except OSError:
        with urlopen(url, timeout=2) as existing:
            if b"X-Corn-App" not in existing.read():
                raise
        if not args.no_browser:
            webbrowser.open(url)
        sys.exit(0)
    if not args.no_browser:
        webbrowser.open(url)
    server.run()
