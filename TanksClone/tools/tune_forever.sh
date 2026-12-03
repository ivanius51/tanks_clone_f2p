#!/bin/sh
# Alternates the relay between labs without end: N iterations each, the GPU is never shared because they run one after another.
# Usage: sh tools/tune_forever.sh "1,2,3,4,5,6,7,8,9,10,12,19,20" relay noshield
SET=$1; shift
cd "$(dirname "$0")/.."
while true; do
  for LAB in "$@"; do
    python tools/tune_loop.py --lab "$LAB" --set "$SET" --iterations 10 --lane "${LANE:-rtx}" --fails 3 $EXTRA >> "tune_labs/$LAB/forever.txt" 2>&1
  done
done
