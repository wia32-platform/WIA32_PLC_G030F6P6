#!/bin/bash
# Host run of the REAL VM core (x86) with a stub port: checks that a program image loads into the Flash image
# area of the STM32G030F6P6 and that preemptive multitasking works. Real-time 1 ms timer.
# usage: tools/host_sim/run.sh image.wia [seconds]
set -e
source "$(dirname "$0")/common.sh"
host_build host.c "$OUT/host"
"$OUT/host" "$1" "${2:-10}"
