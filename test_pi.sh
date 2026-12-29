#!/bin/sh
# Runs all the tests on the Raspberry Pis that QEMU has: a Pi 3 in AArch64, and a Pi Zero and a Pi 2
# in 32-bit code. Then it types at each.
# usage: test_pi.sh FOLDER [MACHINE...]     the folder is the one that build_pi.sh wrote to
# Needs qemu-system-aarch64 and Python. QEMU_PI and PYTHON can say where they are.
set -u
here=$(dirname "$0")
output=$(cd "$1" && (pwd -W 2> /dev/null || pwd))
qemu=${QEMU_PI:-qemu-system-aarch64}
shift
machines=${*:-raspi3b raspi0 raspi2b}

# QEMU puts a 32-bit image in another place than a real Pi does, unless it has the whole ELF file.
kernel_of() {
    if [ "$1" = raspi3b ]; then echo "$output/64/kernel.img"; else echo "$output/32/kernel.elf"; fi
}

# A Pi can't end QEMU, so this waits until the log says that the tests have ended.
run_share() {
    log=$output/$1/share$2.txt
    : > "$log"
    # Panos uses one of the four processors. With a thread for each, the others would only waste time.
    "$qemu" -M "$1" -accel tcg,thread=single -kernel "$(kernel_of "$1")" -append "tests share$2" -display none -monitor none \
        -serial "file:$log" -no-reboot &
    emulator=$!
    for second in $(seq 200); do
        grep -q "^TESTS" "$log" && break
        sleep 1
    done
    kill $emulator
    grep -q "^TESTS PASSED" "$log" || echo "PROBLEM: $1, share $2, after $second seconds" >> "$log"
}

type_at() {
    PI=$1 "${PYTHON:-python3}" "$here/tests/$2.py" "$(kernel_of "$1")" "$output/$1" \
        > "$output/$1/$2.txt" 2>&1 || echo "PROBLEM: $1, $2" >> "$output/$1/$2.txt"
}

for machine in $machines; do
    mkdir -p "$output/$machine"
    for share in 1 2 3; do
        run_share "$machine" "$share" 2> /dev/null &
    done
done
wait
# The programs for the native compilers are in three shares.   type_native MACHINE SHARE
type_native() {
    mkdir -p "$output/$1/native$2"
    PI=$1 "${PYTHON:-python3}" "$here/tests/keys_native.py" "$(kernel_of "$1")" "$output/$1/native$2" "$2" 3 \
        > "$output/$1/keys_native$2.txt" 2>&1 || echo "PROBLEM: $1, keys_native, share $2" >> "$output/$1/keys_native$2.txt"
}

for machine in $machines; do
    for test in keys_console keys_command keys_programs keys_ports keys_card; do
        type_at "$machine" "$test" &
    done
    for share in 1 2 3; do
        type_native "$machine" $share &
    done
    wait
done
for machine in $machines; do
    echo "$machine:"
    cat "$output/$machine"/share?.txt "$output/$machine"/keys_*.txt |
        tr -d '\r' | grep -E "failed$|FAILED|PROBLEM|^    \||Traceback|Error"
done
for machine in $machines; do
    if grep -q "^PROBLEM" "$output/$machine"/*.txt; then
        exit 1
    fi
done
