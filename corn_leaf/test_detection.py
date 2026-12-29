"""Offline regression tests. None of these tests contacts the XIAO."""
import io
import json
import tempfile
import unittest
from pathlib import Path
from time import monotonic
from unittest.mock import patch

import app
from detector import disease
from probe import packet


class TestDetection(unittest.TestCase):
    def test_packets(self):
        header = (b"\r\n--frame\r\nContent-Type: image/jpeg\r\nContent-Length: 4\r\n"
                  b"X-Session: 45\r\nX-Frame: 9\r\n\r\n")
        jpeg = b"\xff\xd8\xff\xd9"
        stream = io.BytesIO((header + jpeg) * 2)
        for _ in range(2):
            self.assertEqual(packet(stream), (45, 9, jpeg))
        with self.assertRaises(ValueError):
            packet(io.BytesIO(header + jpeg[:2]))

    def test_categories(self):
        self.assertFalse(disease([]))
        self.assertFalse(disease([{"cls": 3}]))
        for cls in (0, 1, 2, 4, 5):
            self.assertTrue(disease([{"cls": 3}, {"cls": cls}]))

    def test_ranges(self):
        for invalid in (0, -1, 1.2, 99, 150, 60100, "500", True):
            self.assertFalse(app.settings_ok(invalid, 15))
        for valid in (100, 1000, 60000):
            self.assertTrue(app.settings_ok(valid, 15))
        self.assertFalse(app.settings_ok(100, 96))

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        folder = Path(tmp.name)
        (folder / "corn.onnx").write_bytes(b"")
        (folder / "corn.json").write_text(json.dumps(dict(
            sha256=app.hashlib.sha256(b"").hexdigest(), threshold=.15)))
        with patch.object(app, "Detector"), patch.object(app, "LOCAL", folder):
            self.camera = app.Camera()

    def test_web(self):
        client = app.create_app(self.camera, 8765).test_client()
        headers = {"Host": "127.0.0.1:8765", "X-Corn-App": "1"}
        self.assertEqual(client.get("/api/frame").status_code, 403)
        self.assertEqual(client.get("/api/frame", headers={"Host": headers["Host"]}).status_code, 403)
        def post(body):
            return client.post("/api/settings", headers=headers, json=body).status_code
        self.assertEqual(post({"enable": True}), 409)
        self.assertEqual(post({"hold": 0, "threshold": 15}), 409)
        self.assertEqual(post({"hold": 300, "threshold": 30}), 200)
        self.assertEqual(self.camera.hold, 300)

    @patch("app.device.output", return_value=0)
    def test_output(self, output):
        cam = self.camera
        cam.latest = (2, 3, b"jpeg", monotonic())
        cam.result = (monotonic(), b"jpeg", {"seq": 3})
        cam.demo = True
        self.assertFalse(cam.configure({"enable": True}))
        self.assertFalse(cam.configure({"reset": True}))
        output.assert_not_called()
        cam.demo = False
        cam.snapshot()
        self.assertTrue(cam.configure({"enable": True}))
        cam.last_visit -= 3
        self.assertFalse(cam.snapshot()[1]["enabled"])
        self.assertTrue(cam.configure({"reset": True}))
        output.assert_called_once_with(2)

    @patch("app.device.output", return_value=300)
    @patch("app.decode")
    def test_signal_on_fresh_frames_only(self, decode, output):
        cam = self.camera
        cam.enabled = True
        cam.last_visit = monotonic()
        cam.hold = 300
        frames = iter([(5, 1, 3, 0), (5, 2, 0, 2), (5, 3, 4, 0)])

        def advance(_):
            sid, seq, cls, age = next(frames)
            cam.latest = (sid, seq, b"jpeg", monotonic() - age)
            cam.detector.detect.return_value = [{"cls": cls}]

        with patch("app.sleep", side_effect=advance), self.assertRaises(StopIteration):
            cam.infer()
        output.assert_called_once_with(5, 3, 300)


if __name__ == "__main__":
    unittest.main()
