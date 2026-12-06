"""Does LeanType's next-word data help? Reranks topk output. Usage: context.py SWIPES.jsonl TOPK.tsv DICT.combined"""
import json
import re
import sys

norm = lambda w: re.sub("[^a-z]", "", w.lower())
follows, word = {}, None
for line in open(sys.argv[3], encoding="utf-8"):
    if line.startswith(" word="):
        word = line[6:line.index(",")]
    elif line.startswith("  bigram="):
        follows.setdefault(word, set()).add(norm(line[9:line.index(",")]))

rows = []
for swipe, found in zip(open(sys.argv[1], encoding="utf-8"), open(sys.argv[2], encoding="utf-8"), strict=True):
    s = json.loads(swipe)
    before = s["sentence"].split()[: s["word_idx"]]
    prev = re.sub(r"^\W+|\W+$", "", before[-1]) if before else ""
    # a previous word ending a sentence is no context
    if before and before[-1][-1] in ".!?":
        prev = ""
    nxt = follows.get(prev) or follows.get(prev.lower()) or set()
    cands = [(w, float(score)) for w, score in (c.rsplit(" ", 1) for c in found.split("\t") if c.strip())]
    rows.append((norm(s["word"]), cands, nxt))


def accuracy(part, bonus):
    first = top3 = fixed = broke = 0
    for target, cands, nxt in part:
        ranked = [norm(w) for w, _ in sorted(cands, key=lambda c: -(c[1] + bonus * (norm(c[0]) in nxt)))]
        before = bool(cands) and norm(cands[0][0]) == target
        now = ranked[:1] == [target]
        first += now
        top3 += target in ranked[:3]
        fixed += now and not before
        broke += before and not now
    return f"first {100 * first / len(part):.2f}% top-3 {100 * top3 / len(part):.2f}% fixed {fixed} broke {broke}"


half = len(rows) // 2
print("right word follows previous in dictionary:", sum(t in n for t, _, n in rows), "of", len(rows))
for bonus in (0, 0.25, 0.5, 1, 1.5, 2, 3):
    print(f"bonus {bonus}: tune [{accuracy(rows[:half], bonus)}]  test [{accuracy(rows[half:], bonus)}]")
