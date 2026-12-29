"""Direct local connection to the XIAO, independent of system proxy settings."""
from http.client import HTTPConnection
import json
from time import monotonic

from probe import packet


HOST = "192.168.4.1"


def frames():
    conn = HTTPConnection(HOST, 81, timeout=2)
    try:
        conn.request("GET", "/stream")
        with conn.getresponse() as stream:
            if stream.status != 200 or stream.headers.get_content_type() != "multipart/x-mixed-replace":
                raise ValueError("不是 MJPEG 视频流")
            while True:
                session, frame, jpeg = packet(stream)
                if not session or not frame:
                    raise ValueError("请烧录 CornCamera 固件")
                yield session, frame, jpeg, monotonic()
    finally:
        conn.close()


def output(session=None, frame=0, duration=0):
    conn = HTTPConnection(HOST, 80, timeout=.4)
    try:
        headers = {"Connection": "close"}
        if session is not None:
            headers["X-Corn-Output"] = f"{session},{frame},{duration}"
        conn.request("GET" if session is None else "POST", "/api/output", headers=headers)
        with conn.getresponse() as response:
            if response.status != 200:
                raise ValueError(f"D0 请求未接受 (HTTP {response.status})")
            data = json.loads(response.read(512))
            if duration and data.get("frame") != frame:
                raise ValueError("帧号不匹配")
            return int(data["remaining_ms"])
    finally:
        conn.close()
