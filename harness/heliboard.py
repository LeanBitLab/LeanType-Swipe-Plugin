"""HeliBoard Gesture Data (CC BY-SA 4.0, TEST ONLY, never commit derived files) -> bench JSONL, en-US QWERTY.

Usage: heliboard.py REPO_DIR LAYOUT_TSV OUT.jsonl [N]. Keeps the N swipes with the lowest sha256(uuid).
"""
import collections
import hashlib
import heapq
import json
import pathlib
import subprocess
import sys

repo, layout, out = pathlib.Path(sys.argv[1]), sys.argv[2], sys.argv[3]
limit = int(sys.argv[4]) if len(sys.argv) > 4 else 5000
want = {p[0]: (float(p[1]), float(p[2])) for p in (l.split("\t") for l in open(layout)) if len(p[0]) == 1}
heap, seen, dropped = [], set(), collections.Counter()
for path in sorted(repo.glob("compressed/*/en-US/*.zst")):
    for g in json.loads(subprocess.run(["zstd", "-dc", str(path)], capture_output=True, check=True).stdout):
        word, points = g.get("targetWord"), g.get("gesture") or []
        if not word or not g.get("activeMode") or not g.get("knownLibrary"):
            dropped["no target / background / unknown library"] += 1
            continue
        if len(word) < 2 or not all((c.isascii() and c.isalpha()) or c == "'" for c in word):
            dropped["word"] += 1
            continue
        if len(points) < 2 or len({p["id"] for p in points}) != 1 or g["uuid"] in seen:
            dropped["trace"] += 1
            continue
        keys = {k["value"].lower(): k for k in g["keyboardInfo"]["keys"] if k.get("value", "").lower() in want}
        if len(keys) != 26:
            dropped["not 26 letter keys"] += 1
            continue
        x0 = min(k["left"] for k in keys.values())
        y0 = min(k["top"] for k in keys.values())
        w = max(k["left"] + k["width"] for k in keys.values()) - x0
        h = max(k["top"] + k["height"] for k in keys.values()) - y0
        if any(abs((k["left"] + k["width"] / 2 - x0) / w - want[c][0]) > 0.03
               or abs((k["top"] + k["height"] / 2 - y0) / h - want[c][1]) > 0.05 for c, k in keys.items()):
            dropped["not standard qwerty"] += 1
            continue
        seen.add(g["uuid"])
        swipe = {"word": word, "canvas_width": w, "canvas_height": h, "app": g.get("application"),
                 "data": [{"x": (p["x"] - x0) / w, "y": (p["y"] - y0) / h, "t": p["millis"]} for p in points]}
        order = -int(hashlib.sha256(g["uuid"].encode()).hexdigest()[:12], 16)
        heapq.heappush(heap, (order, g["uuid"], swipe))
        if len(heap) > limit:
            heapq.heappop(heap)
with open(out, "w", encoding="utf-8") as f:
    for _, _, swipe in sorted(heap, reverse=True):
        f.write(json.dumps(swipe) + "\n")
print("kept", len(heap), "of", len(seen), "usable; dropped", dict(dropped))
print("apps", collections.Counter(s["app"] for _, _, s in heap).most_common(5))
