#!/bin/bash
# Deterministic check of time-slice preemption: a 1 ms tick every K VM loop iterations, K swept over a range.
# Looks for phase-locking of the tick with a task loop (slice_max_ms must stay small, iterations roughly equal).
# usage: tools/host_sim/sweep_tick.sh image.wia [K ...]   (default K = 300..6000 step 61)
set -e
source "$(dirname "$0")/common.sh"
IMG="$1"; shift
host_build host_det.c "$OUT/det"
KS=${@:-$(seq 300 61 6000)}
printf "%6s %9s %6s %9s\n" K slice_max over preempt
for K in $KS; do
  d=$("$OUT/det" "$IMG" "$K" 12000 | tr -d '\r' | sed 's/\x1b[^a-zA-Z]*[a-zA-Z]//g' | grep -a DIAG | tail -1)
  printf "%6s %9s %6s %9s\n" "$K" "$(sed -n 's/.*slice_max_ms=\([0-9]*\).*/\1/p' <<<"$d")" "$(sed -n 's/.*over=\([0-9]*\).*/\1/p' <<<"$d")" "$(sed -n 's/.*preempt=\([0-9]*\).*/\1/p' <<<"$d")"
done
