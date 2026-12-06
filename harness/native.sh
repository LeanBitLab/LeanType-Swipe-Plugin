#!/bin/bash
# Real letters straight to the engine (NATIVE=1) vs the earlier stand-in letters, same swipes. Usage: native.sh LOG "lang ..."
LOG=$2; T="TOPK_BIN=build/topk-nat"
for l in $1; do
  case $l in en) a="en-US bench-data/dict/main_en_US.combined 2000 2000";; ru) a="ru bench-data/ru/main_ru.combined 0 2000";; *) a="$l bench-data/dict-ml/main_$l.combined 0 1000";; esac
  echo "PROGRESS $l 0/2 native letters" >> $LOG
  n=$(harness/sweep.sh $a "NATIVE=1 $T" 2>&1 | tail -1)
  echo "PROGRESS $l 1/2 stand-in letters" >> $LOG
  o=$(harness/sweep.sh $a "$T" 2>&1 | tail -1)
  f() { echo "$1" | sed 's/.*first \([0-9.]*\)%.*top-3 \([0-9.]*\)%.*| \([0-9.]*\) ms.*/\1 \/ \2 (\3 ms)/'; }
  echo "$l | native $(f "$n") | stand-in $(f "$o")" >> $LOG.txt
  echo "PROGRESS $l 2/2 native $(f "$n") vs stand-in $(f "$o")" >> $LOG
done
