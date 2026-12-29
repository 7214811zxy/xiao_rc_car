"""Verify the offline image cache and flag labels that need human review."""

from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path


LOCAL = Path(__file__).resolve().parent / "local"


def audit():
    with (LOCAL / "index.ndjson").open(encoding="utf-8") as f:
        names = json.loads(next(f))["class_names"]
        rows = [json.loads(line) for line in f]
    counts = defaultdict(Counter)
    groups = defaultdict(list)
    checked = {}
    for row in rows:
        key = row["id"]
        if key not in checked:
            data = (LOCAL / "images" / (key + ".jpg")).read_bytes()
            checked[key] = (hashlib.sha256(data).hexdigest(), len(data))
        if checked[key] != (row["sha256"], row["bytes"]):
            raise ValueError(f"Cache mismatch: {key}")
        groups[row["sha256"]].append(row)
        for cls, x, y, w, h in row["boxes"]:
            if (str(cls) not in names or not (0 < w <= 1 and 0 < h <= 1)
                    or not (w/2 - .001 <= x <= 1 - w/2 + .001)
                    or not (h/2 - .001 <= y <= 1 - h/2 + .001)):
                raise ValueError(f"Invalid box: {key}")
            counts[row["split"]][cls] += 1

    issues = defaultdict(list)
    sources = set()
    for group in groups.values():
        key = group[0]["id"]
        labels = [r for r in group if r["boxes"]]
        if not labels:
            issues["unlabeled"].append(key)
        if len({r["split"] for r in group}) > 1:
            issues["cross_split"].append(key)
        if len({b[0] for r in labels for b in r["boxes"]}) > 1:
            issues["multiple_classes"].append(key)
        sources.update(r["file"].split(".rf.")[0] for r in labels)

    print(f"{len(rows)} records, {len(groups)} distinct JPEGs, "
          f"{len(sources)} labeled filename groups")
    for split in ("train", "val", "test"):
        print(split, sum(r["split"] == split for r in rows), "images, boxes by class:",
              [counts[split][int(c)] for c in names])
    print({k: len(v) for k, v in issues.items()})
    (LOCAL / "review.json").write_text(json.dumps(issues, indent=2), encoding="utf-8")


if __name__ == "__main__":
    audit()
