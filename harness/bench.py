"""Google-library side of Stage 1. Usage: bench.py build | export SWIPES.jsonl OUT.tsv | score OUT.tsv"""
import json
import os
import pathlib
import re
import signal
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
# the LeanType checkout: $LEANTYPE, else next to this repository
APP = pathlib.Path(os.environ.get("LEANTYPE", HERE.parents[1] / "LeanType"))


def build():
    """Copies the receiver and its manifest entry into LeanType only while building, then restores it."""
    manifest = APP / "app/src/debug/AndroidManifest.xml"
    source = APP / "app/src/debug/java/helium314/keyboard/latin/bench/SwipeBenchReceiver.kt"
    original = manifest.read_bytes()
    assert not source.exists() and b"SwipeBenchReceiver" not in original, "leftover from a killed build"
    entry = (b'        <receiver android:name="helium314.keyboard.latin.bench.SwipeBenchReceiver"\n'
             b'            android:permission="android.permission.DUMP" android:exported="true" />\n')
    end = original.rindex(b"    </application>")
    signal.signal(signal.SIGTERM, lambda *_: sys.exit("terminated"))
    signal.signal(signal.SIGHUP, lambda *_: sys.exit("hung up"))
    try:
        source.write_bytes((HERE / source.name).read_bytes())
        manifest.write_bytes(original[:end] + entry + original[end:])
        code = subprocess.run([APP / "gradlew", "-p", APP, ":app:assembleStandardDebug", "-q"]).returncode
    finally:
        manifest.write_bytes(original)
        source.unlink(missing_ok=True)
    sys.exit(code)


def export(swipes, out):
    with open(swipes, encoding="utf-8") as f, open(out, "w", encoding="utf-8") as o:
        for line in f:
            s = json.loads(line)
            t0 = s["data"][0]["t"]
            trace = ";".join(f"{p['x']:.5f},{p['y']:.5f},{int(p['t'] - t0)}" for p in s["data"])
            o.write(re.sub(r"\s", "", s["word"]) + "\t" + trace + "\n")


def score(path):
    """Same comparison as upstream's default --match ascii: a-z only, lower-cased."""
    norm = lambda w: re.sub("[^a-z]", "", w.lower())
    n = first = top3 = 0
    for line in open(path, encoding="utf-8"):
        if line.startswith("#"):
            print(line.rstrip())
            continue
        word, _, found = line.rstrip("\n").partition("\t")
        top = [norm(w) for w in found.split("|")]
        n += 1
        first += top[0] == norm(word)
        top3 += norm(word) in top[:3]
    print(f"all {n}: first {100 * first / n:.2f}% top-3 {100 * top3 / n:.2f}%")


{"build": build, "export": export, "score": score}[sys.argv[1]](*sys.argv[2:])
