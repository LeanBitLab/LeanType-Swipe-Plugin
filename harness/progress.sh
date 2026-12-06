#!/bin/bash
# Live progress of harness/langs.sh: one bar per language (convert, baseline, setting A) plus an overall bar.
# Redraws every 2 s until all are done. Run from the repo root.
langs=(de fr es pl tr uk el ar he th)
rep() { local i out=""; for ((i=0;i<$2;i++)); do out+="$1"; done; printf "%s" "$out"; }
f=build/ml-all.txt
while :; do
  total=0; out=""
  for l in "${langs[@]}"; do
    lines=$(awk -v l="== $l" '$0==l {s=1; next} /^==/ {s=0} s' $f 2>/dev/null)
    n=$(printf '%s' "$lines" | grep -c .)
    step=0
    [ -f build/ml-$l/swipes-0-1000.pkl ] && step=1
    [ "$n" -ge 1 ] && step=2
    [ "$n" -ge 2 ] && step=3
    total=$((total+step))
    bar=$(rep "#" $step)$(rep "." $((3-step)))
    res=$(printf '%s\n' "$lines" | awk -F'|' 'NF>=3 {gsub(/first |%.*/,"",$2); printf "%s ", $2}' | sed 's/ $//')
    note=""; [ "$step" -eq 0 ] && grep -q "== $l" $f 2>/dev/null && note="converting swipes"
    out+=$(printf '%-3s [%s] %-5s %s' "$l" "$bar" "$res" "$note")$'\n'
  done
  pct=$((100*total/30)); fill=$((pct/5))
  printf '\033[2J\033[H'
  printf 'overall [%s%s] %d%%\n\n' "$(rep "#" $fill)" "$(rep "." $((20-fill)))" $pct
  printf 'steps: convert, baseline, setting A; numbers = first-guess %% baseline, A\n\n%s' "$out"
  [ $total -ge 30 ] && break
  sleep 2
done
echo; cat $f
