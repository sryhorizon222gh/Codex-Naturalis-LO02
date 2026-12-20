#!/bin/sh
set -eu
cd "$(dirname "$0")"
BIN="${BIN:-./build/codex_naturalis}"
test -x "$BIN" || { echo '请先按脚本说明构建游戏。' >&2; exit 1; }
dir=$(mktemp -d)
trap 'rm -f "$dir"/take*.txt; rmdir "$dir"' EXIT
for i in 01-solo 02-local 03-chronicles 04-final; do
  "$BIN" --style ascii --seed 1 --no-save < "inputs/$i.txt" > "$dir/take-$i.txt"
done
{ head -23 inputs/01-solo.txt; cat inputs/solo-rounds-02-10.txt; tail -9 inputs/01-solo.txt | sed "1d;3d;7d"; } | "$BIN" --style ascii --seed 1 --no-save > "$dir/take-fast.txt"
for i in 01-solo fast; do
  for word in "That coordinate is occupied." "Step 5/5" "Round 12 | Final round!" "A (Red) | total 29" "Tybor | total 23" "Winner | A"; do
    grep -Fq "$word" "$dir/take-$i.txt"
  done
done
grep -Fq "Duplicate name" "$dir/take-02-local.txt"
grep -Fq "Round 1 | Regular | Lin (Red)" "$dir/take-02-local.txt"
grep -Fq "Animal diamond" "$dir/take-03-chronicles.txt"
grep -Fq "H (Red) | total 24" "$dir/take-03-chronicles.txt"
grep -Fq "K (Yellow) | total 25" "$dir/take-04-final.txt"
grep -Fq "H (Red) | total 29" "$dir/take-04-final.txt"
grep -Fq "Winner | H" "$dir/take-04-final.txt"
echo '四段演示与单人快进路线均通过核对。'
