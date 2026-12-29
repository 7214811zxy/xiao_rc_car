"""Freeze a source-grouped YOLO split without modifying the downloaded data."""
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import random
import shutil

import cv2
import numpy as np

LOCAL = Path(__file__).resolve().parent / "local"
ROOT = LOCAL / "yolo"


def image(row):
    return LOCAL / "images" / (row["id"] + ".jpg")


def fingerprint(row):
    data = image(row).read_bytes()
    if hashlib.sha256(data).hexdigest() != row["sha256"]:
        raise ValueError("Cache mismatch " + row["id"])
    gray = cv2.imdecode(np.frombuffer(data, np.uint8), cv2.IMREAD_GRAYSCALE)
    thumb = cv2.resize(gray, (32, 32), interpolation=cv2.INTER_AREA)
    ac = cv2.dct(thumb.astype(np.float32))[:8, :8].flatten()[1:]
    return int.from_bytes(np.packbits(ac > np.median(ac)).tobytes(), "big")


def prepare():
    with (LOCAL / "index.ndjson").open(encoding="utf8") as f:
        names = json.loads(next(f))["class_names"]
        labeled = {}
        for line in f:
            row = json.loads(line)
            if row["boxes"]:
                prior = labeled.setdefault(row["sha256"], row)
                if prior["boxes"] != row["boxes"]:
                    raise ValueError("Conflicting annotations")
    rows = list(labeled.values())
    parent = list(range(len(rows)))

    def find(i):
        while i != parent[i]:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i

    # Group all .rf. variants, and near-identical images across filenames.
    sources, buckets, hashes = {}, defaultdict(list), []
    with ThreadPoolExecutor(8) as pool:
        for i, h in enumerate(pool.map(fingerprint, rows)):
            prefix = rows[i]["file"].split(".rf.")[0]
            parent[i] = find(sources.setdefault(prefix, i))
            hashes.append(h)
            # At most four changed bits imply one identical band out of five.
            for offset in range(0, 64, 13):
                band = buckets[offset, (h >> offset) & 8191]
                for j in band:
                    if (h ^ hashes[j]).bit_count() <= 4:
                        parent[find(i)] = find(j)
                band.append(i)

    groups = defaultdict(list)
    for i, row in enumerate(rows):
        groups[find(i)].append(row)
    strata = defaultdict(list)
    for group in groups.values():
        classes = Counter(b[0] for row in group for b in row["boxes"])
        strata[classes.most_common(1)[0][0]].append(group)
    rng = random.Random(42)
    splits = defaultdict(list)
    for groups_for_class in strata.values():
        rng.shuffle(groups_for_class)
        n = round(len(groups_for_class) * .1)
        for i, group in enumerate(groups_for_class):
            split = "test" if i < n else "val" if i < 2*n else "train"
            # One representative per source prevents inflated scores and oversampling.
            splits[split].append(rng.choice(group))
    print(len(rows), "labeled JPEGs,", len(sources), "prefixes,", len(groups), "groups")
    ROOT.mkdir(exist_ok=True)
    for split, chosen in splits.items():
        paths, counts = [], Counter()
        for row in chosen:
            key = row["id"]
            dst = ROOT / "images" / (key + ".jpg")
            label = ROOT / "labels" / (key + ".txt")
            dst.parent.mkdir(exist_ok=True)
            label.parent.mkdir(exist_ok=True)
            if not dst.exists():
                try:
                    os.link(image(row), dst)
                except OSError:
                    shutil.copyfile(image(row), dst)
            label.write_text("".join(" ".join(map(str, b)) + "\n" for b in row["boxes"]))
            paths.append("./images/" + dst.name)
            counts.update(b[0] for b in row["boxes"])
        if set(counts) != set(range(6)):
            raise ValueError("A split is missing classes")
        print(split, len(paths), dict(sorted(counts.items())))
        (ROOT / (split + ".txt")).write_text("\n".join(paths) + "\n")
    config = {"path": ROOT.as_posix(), "names": list(names.values()),
              **{s: s + ".txt" for s in splits}}
    (ROOT / "data.yaml").write_text(json.dumps(config), encoding="utf8")


if __name__ == "__main__":
    prepare()
