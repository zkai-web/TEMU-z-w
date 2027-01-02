#!/usr/bin/env bash
# Build both programs in isolation and verify the checked-in ROMs and traces.
set -euo pipefail
tests=$(cd "$(dirname "$0")" && pwd)
temu=$tests/../../../../TEMU
work=$(mktemp -d)
echo "TEMU results: $work"
cp -R "$temu/Makefile" "$temu/temu" "$temu/loongarch_sc" "$tests/t1.S" "$tests/t2.S" "$work/"
cd "$work"
make -B build/temu
for test in t1 t2; do
    make -B -C loongarch_sc USER_PROGRAM="$test" TESTCASE_SRC_DIR=../
    printf 'c\nq\n' | ./build/temu "$test" | tee "$test.log"
    # The final word of each linear program must be its TEMU stop marker.
    stop=$(printf '%08x' "$((0x80000000 + $(wc -c < inst.bin) - 4))")
    grep -E "HIT GOOD TRAP.*0x$stop([[:space:]]|$)" "$test.log"
    cp golden_trace.txt "$test.trace"
    diff -u "$tests/$test.expected" "$test.trace"
    diff -u "$tests/$test"_inst.coe "loongarch_sc/build/$test"_inst.coe
    diff -u "$tests/$test"_data.coe "loongarch_sc/build/$test"_data.coe
    echo "PASS $test: $(wc -l < "$test.trace") writebacks and both COEs"
done
