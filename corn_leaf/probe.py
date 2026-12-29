"""Read XIAO MJPEG or replay cached JPEGs on loopback. No GPIO writes."""

import argparse
from contextlib import contextmanager
from http.client import HTTPConnection
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
from threading import Thread
from time import perf_counter, sleep

import cv2
import numpy as np


LOCAL = Path(__file__).resolve().parent / "local"


@contextmanager
def source(camera, count):
    if camera:
        yield "192.168.4.1", 81
        return

    samples = []
    for path in sorted((LOCAL / "images").glob("*.jpg"))[:24]:
        image = cv2.imdecode(np.frombuffer(path.read_bytes(), np.uint8), cv2.IMREAD_COLOR)
        # Simulate VGA framing. This does not reproduce the camera's optical quality.
        frame = cv2.resize(image, (640, 640))[80:560]
        samples.append(cv2.imencode(".jpg", frame, [cv2.IMWRITE_JPEG_QUALITY, 70])[1].tobytes())
    if not samples:
        raise FileNotFoundError("Run cache.py before replay")

    class Replay(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def do_GET(self):
            if self.path != "/stream":
                self.send_error(404)
                return
            self.send_response(200)
            self.send_header("Content-Type", "multipart/x-mixed-replace;boundary=frame")
            self.send_header("Transfer-Encoding", "chunked")
            self.end_headers()
            for n in range(count):
                start = perf_counter()
                jpeg = samples[n % len(samples)]
                header = (f"\r\n--frame\r\nContent-Type: image/jpeg\r\n"
                          f"Content-Length: {len(jpeg)}\r\n\r\n").encode()
                for part in (header, jpeg):
                    self.wfile.write(b"%x\r\n" % len(part) + part + b"\r\n")
                if n + 1 < count:
                    sleep(max(0, start + 0.04 - perf_counter()))
            self.wfile.write(b"0\r\n\r\n")
            self.close_connection = True

    with HTTPServer(("127.0.0.1", 0), Replay) as server:
        thread = Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            yield server.server_address
        finally:
            server.shutdown()
            thread.join()


def packet(stream):
    if stream.readline(128) != b"\r\n" or stream.readline(128) != b"--frame\r\n":
        raise ValueError("Missing XIAO frame boundary")
    if stream.readline(128).lower() != b"content-type: image/jpeg\r\n":
        raise ValueError("Expected JPEG")
    field, _, value = stream.readline(128).partition(b":")
    if field.lower() != b"content-length":
        raise ValueError("Invalid frame header")
    size = int(value)
    headers = {}
    for _ in range(5):
        line = stream.readline(128)
        if line == b"\r\n":
            break
        name, _, value = line.partition(b":")
        headers[name.lower()] = int(value)
    else:
        raise ValueError("Invalid MJPEG headers")
    if not 0 < size <= 2_000_000:
        raise ValueError("Invalid frame length")
    data = stream.read(size)
    if len(data) != size or not data.endswith(b"\xff\xd9"):
        raise ValueError("Incomplete JPEG")
    return headers.get(b"x-session"), headers.get(b"x-frame"), data


def decode(data):
    frame = cv2.imdecode(np.frombuffer(data, np.uint8), cv2.IMREAD_COLOR)
    if frame is None or frame.shape != (480, 640, 3):
        raise ValueError("Expected a 640x480 JPEG")
    return frame


def read_frame(stream):
    return decode(packet(stream)[2])


def receive(host, port, count):
    conn = HTTPConnection(host, port, timeout=4)
    frames = []
    try:
        conn.request("GET", "/stream")
        with conn.getresponse() as stream:
            if stream.status != 200 or stream.headers.get_content_type() != "multipart/x-mixed-replace":
                raise ValueError(f"Expected MJPEG, got HTTP {stream.status}")
            for n in range(count):
                frame = read_frame(stream)
                if n == 0:
                    start = perf_counter()
                if n < 24:
                    frames.append(frame)
            elapsed = perf_counter() - start
            print(f"{host}: {count} VGA frames, {(count - 1) / elapsed:.2f} FPS")
    finally:
        conn.close()
    return frames


def benchmark(frames):
    net = cv2.dnn.readNetFromONNX(str(LOCAL / "untrained-probe.onnx"))
    net.setPreferableBackend(cv2.dnn.DNN_BACKEND_OPENCV)
    net.setPreferableTarget(cv2.dnn.DNN_TARGET_CPU)
    timings = []
    for i in range(105):
        start = perf_counter()
        square = cv2.copyMakeBorder(frames[i % len(frames)], 80, 80, 0, 0,
                                    cv2.BORDER_CONSTANT, value=(114, 114, 114))
        net.setInput(cv2.dnn.blobFromImage(square, 1 / 255, swapRB=True))
        output = net.forward()
        duration = perf_counter() - start
        if output.shape != (1, 10, 8400) or not np.isfinite(output).all():
            raise ValueError("Invalid six-class YOLOv8n output")
        if i >= 5:
            timings.append(duration * 1000)
    median, p95 = np.percentile(timings, [50, 95])
    print(f"Untrained CPU, preprocessing + forward only, 100 runs: "
          f"median {median:.1f} ms, p95 {p95:.1f} ms")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--camera", action="store_true", help="read the active XIAO stream")
    parser.add_argument("--frames", type=int, default=100)
    parser.add_argument("--benchmark", action="store_true", help="requires export_probe.py first")
    args = parser.parse_args()
    if args.frames < 2:
        parser.error("need at least two frames")
    cv2.setNumThreads(6)
    with source(args.camera, args.frames) as address:
        batch = receive(*address, args.frames)
    if args.benchmark:
        benchmark(batch)
