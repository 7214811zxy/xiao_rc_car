"""Cache the supplied Ultralytics JPEGs locally without retaining signed URLs."""

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import hashlib
from io import BytesIO
import json
from pathlib import Path
import re
from threading import local
import time
from urllib.parse import urlsplit

from PIL import Image
import requests


LOCAL = Path(__file__).resolve().parent / "local"
workers = local()


def image_id(row):
    url = urlsplit(row["url"])
    if (url.scheme != "https" or url.netloc != "cdn.ul.run"
            or not re.fullmatch(r"/eu/i/[0-9a-f]{32}\.jpg", url.path)):
        raise ValueError("Unexpected image URL in manifest")
    return Path(url.path).stem


def read_manifest(path):
    with path.open(encoding="utf-8-sig") as manifest:
        header = json.loads(next(manifest))
        if header["type"] != "dataset" or header["task"] != "detect":
            raise ValueError("Expected a detection dataset")
        rows = [json.loads(line) for line in manifest if line.strip()]
    for row in rows:
        if row["type"] != "image" or row["split"] not in ("train", "val", "test"):
            raise ValueError("Unexpected record")
        image_id(row)
    return header, rows


def verify(data, row):
    with Image.open(BytesIO(data), formats=["JPEG"]) as image:
        if image.size != (row["width"], row["height"]):
            raise ValueError("Unexpected image dimensions")
        image.load()
    return hashlib.sha256(data).hexdigest()


def fetch(row, folder):
    key = image_id(row)
    path = folder / (key + ".jpg")
    if path.exists():
        data = path.read_bytes()
        try:
            return verify(data, row), len(data)
        except (OSError, ValueError):
            pass
    if not hasattr(workers, "session"):
        workers.session = requests.Session()
    for attempt in range(4):
        try:
            response = workers.session.get(row["url"], timeout=(8, 20), allow_redirects=False)
            if response.status_code in (401, 403):
                raise PermissionError("Refresh the signed manifest")
            if response.status_code != 200:
                raise OSError(f"HTTP {response.status_code}")
            data = response.content
            digest = verify(data, row)
            part = path.with_suffix(".part")
            part.write_bytes(data)
            part.replace(path)
            return digest, len(data)
        except (OSError, ValueError) as exc:
            if attempt == 3 or isinstance(exc, PermissionError):
                raise
            time.sleep(2 ** attempt)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--workers", type=int, default=12, choices=range(1, 25))
    args = parser.parse_args()
    header, rows = read_manifest(args.manifest)
    folder = LOCAL / "images"
    folder.mkdir(parents=True, exist_ok=True)
    unique = {image_id(row): row for row in rows}
    print(f"{len(rows)} rows, {len(unique)} unique URLs", flush=True)
    cached = {}
    with ThreadPoolExecutor(args.workers) as pool:
        jobs = {pool.submit(fetch, row, folder): key for key, row in unique.items()}
        for count, job in enumerate(as_completed(jobs), 1):
            key = jobs[job]
            try:
                cached[key] = job.result()
            except (OSError, ValueError) as exc:
                print(f"{key}: {type(exc).__name__}", flush=True)
            if count % 250 == 0:
                print(f"{count}/{len(unique)} checked, {count - len(cached)} failed", flush=True)
    if len(cached) != len(unique):
        raise SystemExit("Incomplete cache. Check connectivity or renew the manifest and rerun.")
    index = LOCAL / "index.ndjson"
    temp = index.with_suffix(".part")
    with temp.open("w", encoding="utf-8") as stream:
        print(json.dumps({"class_names": header["class_names"]}), file=stream)
        for row in rows:
            key = image_id(row)
            digest, size = cached[key]
            record = {k: row[k] for k in ("file", "split", "width", "height")}
            record.update(id=key, sha256=digest, bytes=size, boxes=row.get("annotations", {}).get("boxes", []))
            print(json.dumps(record), file=stream)
    temp.replace(index)
    print(f"{len(cached)} verified JPEGs, {sum(n for _, n in cached.values())} bytes")
    print(index)


if __name__ == "__main__":
    main()
