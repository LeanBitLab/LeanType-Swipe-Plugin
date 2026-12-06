#!/bin/bash
# One-factor sweep of shape-matching settings: sweep.sh LANG WORDLIST OFFSET COUNT "VAR=val VAR=val" ...  (each quoted arg is one run)
# Prints: settings, first, top-3, mean decode ms per swipe. Run from the repo root.
lang=$1; words=$2; off=$3; cnt=$4; shift 4
for cfg in "$@"; do
  rm -f build/timing.txt
  out=$(env $cfg OFFSET=$off SHAPE_ONLY=1 TIMING_FILE=build/timing.txt python3 -I harness/multilang.py $lang $words $cnt 2>&1 | tail -1)
  ms=$(awk '{s+=$1; n+=$2; h+=$3} END {printf "%.2f ms", 1000*s/n; if (h > 0) printf " | recall %.1f%%", 100*h/n}' build/timing.txt)
  echo "$cfg | $(echo "$out" | sed 's/.*first/first/; s/ (.*//') | $ms"
done
