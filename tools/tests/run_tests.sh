#!/bin/bash
# Regression tests for the VM core on the host (x86): runs the REAL core code with a stub port.
#  - no instruction is a silent NOP: float opcodes that are not implemented, unknown RWCNTX/EXTFN/MODE numbers
#    end in MODEERROR (or the image is rejected at load time when VM_VERIFY_ENABLE=1);
#  - PSHR/POPR save and restore R0..R15 around a call.
# Needs only gcc and python3.   usage: tools/tests/run_tests.sh
set -u
source "$(dirname "$0")/../host_sim/common.sh"
MK="python3 $ROOT/tools/tests/make_image.py"
pass=0; fail=0

run() {   # run <binary> <name> <expected substring> words...
    local bin="$1" name="$2" want="$3"; shift 3
    $MK "$OUT/t.wia" "$@" && local got; got=$(timeout 10 "$bin" "$OUT/t.wia" 2>&1 | grep RESULT); [ -n "$got" ] || got="(no result: hang or crash)"
    if [[ "$got" == *"$want"* ]]; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL: $name: want [$want], got [$got]"; fi
}

build() { host_build host_test.c "$OUT/$1" "${@:2}" || { echo "build failed"; exit 1; }; }
build rt                                   # runtime checks (VM_VERIFY_ENABLE=0, the default), no float
build rt_float -DVM_FLOAT_SUPPORT=1        # same, float instructions on
build vf -DVM_VERIFY_ENABLE=1              # static verification at load time

ERR="state=4"; PARKED="state=0"; REJECTED="state=2"
LOOP="JMPI"                                 # JMPI with offset 0: parks on itself

echo "== opcodes that must never be a silent NOP"
for op in ADDF SUBF MULF DIVF MULFI DIVFI ADDFM SUBFM MULFM DIVFM MOVF MOVIF MOVRF; do
    run "$OUT/rt"       "$op (run time)"        "$ERR"      "$op" "$LOOP"
    run "$OUT/rt_float" "$op (float on)"        "$ERR"      "$op" "$LOOP"
    run "$OUT/vf"       "$op (verifier)"        "$REJECTED" "$op" "$LOOP"
done
for op in ADDFI SUBFI MOVFR; do
    run "$OUT/rt"       "$op, float off"        "$ERR"      "$op" "$LOOP"
    run "$OUT/vf"       "$op, float off (ver.)" "$REJECTED" "$op" "$LOOP"
    run "$OUT/rt_float" "$op, float on"         "$PARKED"   "$op" "$LOOP"
done
for op in JGREF JGEQF JLEQF; do
    run "$OUT/rt"       "$op, float off"        "$ERR"      "$op" "$LOOP"
    run "$OUT/rt_float" "$op, float on"         "$PARKED"   "$op:imm=1" "NOP" "$LOOP"
done
run "$OUT/rt" "unassigned opcode 0xFF"          "$ERR"      0xFF000000 "$LOOP"

echo "== RWCNTX, MODE, EXTFN with unknown numbers"
for k in 6 7 15; do
    run "$OUT/rt" "RWCNTX kind $k"  "$ERR"      "RWCNTX:kind=$k" "$LOOP"
    run "$OUT/vf" "RWCNTX kind $k (verifier)" "$REJECTED" "RWCNTX:kind=$k" "$LOOP"
done
for m in 5 6 9 10 11 12 14 15 99; do
    run "$OUT/rt" "MODE $m"  "$ERR"      "MODE:imm=$m" "$LOOP"
    run "$OUT/vf" "MODE $m (verifier)" "$REJECTED" "MODE:imm=$m" "$LOOP"
done
run "$OUT/rt" "MODE 7 (internal state)" "$ERR" "MODE:imm=7" "$LOOP"
for c in 0 5 31 61x 70 300; do
    [[ $c == 61x ]] && continue
    run "$OUT/rt" "EXTFN $c" "$ERR" "EXTFN:imm=$c" "$LOOP"
done
run "$OUT/rt" "EXTFN 36 (AI3, port has 3 inputs)" "$ERR"    "EXTFN:imm=36" "$LOOP"
run "$OUT/rt" "EXTFN 46 (DI)"                      "$PARKED" "EXTFN:a=0,imm=46" "$LOOP"

echo "== PSHR / POPR"
# R0 = 7, R1 = 8; PSHR; R0 = 99, R1 = 98; POPR  ->  R0 = 7, R1 = 8, SP back at its start value
run "$OUT/rt" "PSHR/POPR restore R0/R1" "r0=7 r1=8" \
    "MOVI:a=0,imm=7" "MOVI:a=1,imm=8" "RWCNTX:kind=4" "MOVI:a=0,imm=99" "MOVI:a=1,imm=98" "RWCNTX:kind=5" "$LOOP"
run "$OUT/rt" "POPR without PSHR is an error" "$ERR" "RWCNTX:kind=5" "$LOOP"
run "$OUT/vf" "PSHR/POPR pass the verifier"   "$PARKED" "RWCNTX:kind=4" "RWCNTX:kind=5" "$LOOP"

echo
echo "passed: $pass, failed: $fail"
[ "$fail" -eq 0 ]
