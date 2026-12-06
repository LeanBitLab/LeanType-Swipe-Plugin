#!/bin/bash
# Coverage cutoff (G_MAXMISS) off vs 1.5 vs 1.2 on each language. Usage: maxmiss.sh LOG ; run from the repo root.
# Appends PROGRESS lines to LOG and result lines to LOG.txt. Watch: progress-bar LOG --items en ru de ...
LOG=$1; T="TOPK_BIN=build/topk-new"
run() { # lang wordlist offset count
  local l=$1 out=""
  echo "PROGRESS $l 0/3 no cutoff" >> $LOG
  o0=$(harness/sweep.sh $2 $3 $4 $5 "$T" 2>&1 | tail -1)
  echo "PROGRESS $l 1/3 cutoff 1.5" >> $LOG
  o1=$(harness/sweep.sh $2 $3 $4 $5 "$T G_MAXMISS=1.5" 2>&1 | tail -1)
  echo "PROGRESS $l 2/3 cutoff 1.2" >> $LOG
  o2=$(harness/sweep.sh $2 $3 $4 $5 "$T G_MAXMISS=1.2" 2>&1 | tail -1)
  f() { echo "$1" | sed 's/.*first \([0-9.]*\)%.*| \([0-9.]*\) ms.*/\1 (\2 ms)/'; }
  echo "$l | off $(f "$o0") | 1.5 $(f "$o1") | 1.2 $(f "$o2")" >> $LOG.txt
  echo "PROGRESS $l 3/3 first $(f "$o0") -> 1.5 $(f "$o1") -> 1.2 $(f "$o2")" >> $LOG
}
run en en-US bench-data/dict/main_en_US.combined 2000 2000
run ru ru bench-data/ru/main_ru.combined 0 2000
for l in de es fr pl tr uk el ar; do run $l $l bench-data/dict-ml/main_$l.combined 0 1000; done
