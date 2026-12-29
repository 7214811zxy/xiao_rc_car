"""Bundle the PC runtime and its validated model. Never include Wi-Fi secrets."""
import hashlib
import json
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parent
local = root / "local"
manifest = json.loads((local / "corn.json").read_text())
if hashlib.sha256((local / "corn.onnx").read_bytes()).hexdigest() != manifest["sha256"]:
    raise ValueError("Model checksum mismatch")
files = ["app.py", "detector.py", "device.py", "probe.py", "index.html",
         "requirements.txt", "README.md", "start.cmd", "start.command",
         "local/corn.json", "local/corn.onnx"]
output = local / "CornLeaf-PC.zip"
with ZipFile(output, "w", compression=ZIP_DEFLATED) as archive:
    for name in files:
        data = (root / name).read_bytes()
        if name.endswith(".cmd"):
            data = data.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
        if name.endswith(".command"):
            data = data.replace(b"\r\n", b"\n")
        archive.writestr("CornLeaf/" + name, data)
        info = archive.infolist()[-1]
        info.create_system = 3
        info.external_attr = (0o100755 if name.endswith(".command") else 0o100644) << 16
with ZipFile(output) as archive:
    if archive.testzip() is not None:
        raise ValueError("Invalid ZIP")
print(output)
