import json,re,subprocess,collections
n=lambda w:re.sub("[^a-z']","",w.lower())
a=lambda w:re.sub("[^a-z]","",w.lower())
cats={'2-3 letters':lambda w:len(a(w))<=3,'4-6':lambda w:4<=len(a(w))<=6,'7+':lambda w:len(a(w))>=7,
      'double letter':lambda w:bool(re.search(r'(.)\1',a(w))),'apostrophe':lambda w:"'" in w}
sw=[json.loads(l)['word'] for l in open('bench-data/eval/heliboard-en.jsonl')]
rows=[l.rstrip('\n').split('\t') for l in open('bench-data/eval/google-heliboard.tsv') if not l.startswith('#')]
assert len(rows)==len(sw)
o=subprocess.run(['build/openswipe/swipenet-bench','--model','models/swipe-model.bin','--words','bench-data/dict/lt-en_US-words.tsv','--layout','upstream/openswipe/scripts/swipe/layouts/qwerty.tsv','--match','lookup','--misses','100000','bench-data/eval/heliboard-en-device.jsonl'],capture_output=True,text=True,check=True).stdout.splitlines()
om=[l.split()[1].rstrip('*') for l in o if l.startswith('miss ')]
print(o[-1])
print('category           n   google  openswipe   (first guess %, apostrophes must match)')
gm=[w for w,r in zip(sw,rows) if n(r[1].split('|')[0])!=n(w)]
print(f"{'all':14}{len(sw):6} {100-100*len(gm)/len(sw):7.2f} {100-100*len(om)/len(sw):7.2f}")
for k,f in cats.items():
    t=sum(f(w.lower()) for w in sw)
    print(f"{k:14}{t:6} {100-100*sum(f(w.lower()) for w in gm)/t:7.2f} {100-100*sum(f(w) for w in om)/t:7.2f}")
print('apostrophe misses openswipe', collections.Counter(w for w in om if "'" in w).most_common(8))
