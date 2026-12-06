"""Accuracy on HeliBoard swipes (CC BY-SA: test only, keep outputs in build/).

Usage: multilang.py LANG WORDLIST.combined [MAX_SWIPES]
Runs build/topk with shape matching only and with the model."""
import json
import pathlib
import subprocess
import sys
import time
import types
from collections import defaultdict

HERE = pathlib.Path(__file__).resolve().parent.parent
sys.modules["zstandard"] = types.ModuleType("zstandard")  # unused here, files go through the zstd tool
sys.path.insert(0, str(HERE / "upstream/openswipe/scripts/swipe"))
import heliboard_to_jsonl as upstream  # noqa: E402

lang, wordlist = sys.argv[1], sys.argv[2]
limit = int(sys.argv[3]) if len(sys.argv) > 3 else 2000
import os
offset = int(os.environ.get('OFFSET', 0))  # skip the first swipes: keeps a tuning slice apart from the test slice
shape_only = bool(os.environ.get('SHAPE_ONLY'))
seen = 0
work = HERE / "build" / ("ml-" + lang)
work.mkdir(parents=True, exist_ok=True)
# The engine only maps characters below U+0180, so other scripts get a stand-in per letter. Matching uses key positions
# only, so nothing else changes. Words are translated on the way in and back on the way out.
entries = []
with open(wordlist, encoding="utf-8") as f:
    for line in f:
        if line.startswith(" word="):
            fields = dict(x.strip().split("=", 1) for x in line.strip().split(",") if "=" in x)
            if int(fields["f"]) > 0:
                entries.append((fields["word"], fields["f"]))
words = work / "words.tsv"

# Some lists (Arabic, Hebrew here) carry frequencies that are not word counts: a quarter of the words sit at 200+ and
# gibberish tops the list. Real lists put almost nothing there. Such a list gets no frequency weight.
_fs = sorted(int(fr) for _, fr in entries)
flat = bool(_fs) and (sum(v >= 200 for v in _fs) / len(_fs) > 0.05 or _fs[len(_fs) // 2] > 128)
if flat and "G_FREQW" not in os.environ and not os.environ.get("NOFLAT"):
    os.environ["G_FREQW"] = "0"
    print(f"{lang}: word frequencies look uninformative, frequency weight set to 0")

groups, drops = defaultdict(list), defaultdict(int)
repo = HERE / "bench-data/heliboard/repo/compressed"
import pickle
cache = work / f'swipes-{offset}-{limit}.pkl'  # zstd decode and conversion dominate the run: do them once
if cache.exists():
    groups, drops = pickle.loads(cache.read_bytes())
else:
    count = 0
    for path in sorted(repo.glob(f"batch_*/{lang}/*.zst")):
        for g in json.loads(subprocess.run(["zstd", "-dc", path], capture_output=True, check=True).stdout):
            if count >= limit:
                break
            result, why = upstream.convert(g, lang, lang, lang)
            if why:
                drops[why] += 1
                continue
            rec, _, lid, _, keys, _, _ = result
            seen += 1
            if seen <= offset:
                continue
            groups[lid].append((rec, keys))
            count += 1

    cache.write_bytes(pickle.dumps((groups, drops)))

# Letters from U+0180 up get a free stand-in below U+0180, chosen per language from the layout's own keys.
layout_chars = {ch.lower() for rows in groups.values() for ch in rows[0][1] if len(ch.lower()) == 1}  # 'İ'.lower() is two characters
high = sorted(ch for ch in layout_chars if ord(ch) >= 0x180)
taken = {ch for w, _ in entries for ch in w.lower() if ord(ch) < 0x180} | {ch for ch in layout_chars if ord(ch) < 0x180}
free = [chr(i) for i in range(0x100, 0x180) if chr(i) not in taken] + [chr(i) for i in range(0x80, 0x100) if chr(i) not in taken]
if len(high) > len(free):
    sys.exit(f"{lang}: {len(high)} layout letters need a stand-in, only {len(free)} free")
to_engine = str.maketrans(dict(zip(high, free)))
from_engine = str.maketrans(dict(zip(free, high)))
import unicodedata


def fold(ch):
    """A letter the layout has stays; an accented or marked one folds to its base letter when the layout has that."""
    if ch in layout_chars or ord(ch) < 0x180:
        return ch
    base = "".join(c for c in unicodedata.normalize("NFD", ch) if not unicodedata.combining(c))
    return base if len(base) == 1 and base in layout_chars else None


skipped, best = 0, {}
native = bool(os.environ.get("NATIVE"))  # real letters straight to the engine: it folds and lower-cases them itself
if native:
    to_engine = str.maketrans({})
    from_engine = str.maketrans({})
for w, fr in entries:
    if native:
        best[w] = max(best.get(w, 0), int(fr))
        continue
    lw = w.lower()
    out = []
    for ch in lw:
        f = fold(ch) if ord(ch) >= 0x180 else ch
        if f is None:
            break
        out.append(f)
    else:
        text = "".join(out)
        if any(ord(ch) >= 0x180 for ch in text):
            text = text.translate(to_engine)
        best[text] = max(best.get(text, 0), int(fr))  # words that differ only by accents share one entry
        continue
    skipped += 1  # needs a letter the layout does not have
with open(words, "w", encoding="utf-8") as o:
    for text, fr in best.items():
        o.write(f"{text}\t{fr}\n")
print(f"{lang}: {len(high)} stand-in letters, {skipped} of {len(entries)} words skipped (letters not on the layout), {len(best)} kept")

norm = lambda w: "".join((fold(c) or c) if ord(c) >= 0x180 else c for c in w.lower().replace("ё", "е") if c.isalpha())
vocabulary = {norm(line.split("\t")[0].translate(from_engine)) for line in open(words, encoding="utf-8")}
swipes = [r for rows in groups.values() for r, _ in rows]
known = sum(norm(r["word"]) in vocabulary for r in swipes)
print(f"{lang}: {len(swipes)} swipes on {len(groups)} layouts, target in word list {100 * known / len(swipes):.1f}%, dropped {dict(drops)}")

for name, model in (("shape matching only", "-"),) + (() if shape_only else (("with model", str(HERE / "models/swipe-model.bin")),)):
    first = top3 = 0
    start = time.time()
    for lid, rows in groups.items():
        keys = rows[0][1]
        (work / "layout.tsv").write_text("letter\tcx\tcy\thalf_w\thalf_h\n"
            + "".join(f"{c.translate(to_engine)}\t{v[0]:.5f}\t{v[1]:.5f}\t{v[2]:.5f}\t{v[3]:.5f}\n" for c, v in keys.items()), encoding="utf-8")
        (work / "swipes.tsv").write_text("".join(
            r["word"] + "\t" + ";".join(f"{p['x']},{p['y']},{p['t']}" for p in r["data"]) + "\n" for r, _ in rows), encoding="utf-8")
        aspect = sum(r["canvas_height"] / r["canvas_width"] for r, _ in rows) / len(rows)
        out = subprocess.run([os.environ.get("TOPK_BIN", str(HERE / "build/topk")), model, words, work / "layout.tsv", work / "swipes.tsv", str(aspect)],
                             capture_output=True, text=True, check=True).stdout.splitlines()
        assert len(out) == len(rows)
        for (r, _), line in zip(rows, out):
            found = [norm(c.rsplit(" ", 1)[0].translate(from_engine)) for c in line.split("\t") if c.strip()]
            if os.environ.get("DUMP"):
                with open(os.environ["DUMP"], "a", encoding="utf-8") as dump:
                    dump.write(f"{norm(r['word'])}\t{' '.join(found[:3])}\n")
            first += found[:1] == [norm(r["word"])]
            top3 += norm(r["word"]) in found[:3]
    print(f"  {name}: first {100 * first / len(swipes):.1f}% top-3 {100 * top3 / len(swipes):.1f}% ({time.time() - start:.0f} s)")
