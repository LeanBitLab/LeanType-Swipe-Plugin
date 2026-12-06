#!/bin/bash
# Baseline vs setting A on each language (never tuned on). Usage: langs.sh "de fr ..." LOG ; run from the repo root.
# Appends PROGRESS lines to LOG (watch with: progress-bar LOG --items de fr ...) and the result lines to LOG.txt.
A="G_BAND=3 G_ENDKEYS=4 G_STEPS=32 G_LENLO=0.7 G_LENHI=1.5"
LOG=$2
for l in $1; do
  echo "PROGRESS $l 0/2 converting and running baseline" >> $LOG
  b=$(harness/sweep.sh $l bench-data/dict-ml/main_$l.combined 0 1000 "X=base" 2>&1 | tail -1)
  echo "PROGRESS $l 1/2 running setting A" >> $LOG
  a=$(harness/sweep.sh $l bench-data/dict-ml/main_$l.combined 0 1000 "$A" 2>&1 | tail -1)
  echo "$l | base: ${b#* | } | A: ${a#* | }" >> $LOG.txt
  if [[ "$b" == *first* && "$a" == *first* ]]; then
    f() { echo "$1" | sed 's/.*first \([0-9.]*\)%.*/\1/'; }
    echo "PROGRESS $l 2/2 first $(f "$b") -> $(f "$a")" >> $LOG
  else
    echo "PROGRESS $l 2/2 ERROR $(echo "$b$a" | tr -d '\n' | cut -c1-60)" >> $LOG
  fi
done
