#!/bin/sh
# Runs the tests on what build.sh built, and types at the kernel.
# usage: test.sh FOLDER
# Needs qemu-system-i386 and Python. QEMU and PYTHON can say where they are.
set -e
here=$(dirname "$0")
# Some of the tests run elsewhere, so they need the whole path. Only MSYS2 has -W, for a path that Windows knows.
output=$(cd "$1" && (pwd -W 2> /dev/null || pwd))

"$output/host_tests" > "$output/host.txt" || echo "PROBLEM: the tests" >> "$output/host.txt"
echo "ordinary program:"
cat "$output/host.txt"

# A dozen things at once: three copies of the kernel each run a share of the tests, eight are typed at,
# and the devices for files are tested here. Each part's output is shown when it has ended.
for test in keys_console keys_files keys_command keys_programs keys_ports; do
    "${PYTHON:-python3}" "$here/tests/$test.py" "$output/panos-x86.bin" "$output" \
        > "$output/$test.txt" 2>&1 || echo "PROBLEM: $test" >> "$output/$test.txt" &
done
# The programs for the native compilers are in three shares.
for share in 1 2 3; do
    mkdir -p "$output/native$share"
    "${PYTHON:-python3}" "$here/tests/keys_native.py" "$output/panos-x86.bin" "$output/native$share" $share 3 \
        > "$output/keys_native$share.txt" 2>&1 || echo "PROBLEM: keys_native, share $share" >> "$output/keys_native$share.txt" &
done
for test in device_test stream_test; do
    "${PYTHON:-python3}" "$here/tests/disc/$test.py" "$output/file_tool" "$output/disc_tool" \
        "$output/$test" || echo "PROBLEM: $test"
done > "$output/files.txt" 2>&1 &
"${PYTHON:-python3}" "$here/tests/programs/run_test.py" "$output/run_tool" "$output/programs" \
    > "$output/programs.txt" 2>&1 || echo "PROBLEM: run_test" >> "$output/programs.txt"
"${PYTHON:-python3}" "$here/tests/screen/screen_test.py" "$output/screen_tool" "$output/screen" \
    > "$output/screen.txt" 2>&1 || echo "PROBLEM: screen_test" >> "$output/screen.txt"

run_share() {
    timeout 300 "${QEMU:-qemu-system-i386}" -kernel "$output/panos-x86.bin" \
        -append "tests share$1" -display none -serial "file:$output/kernel$1.txt" -no-reboot \
        -device isa-debug-exit,iobase=0xf4,iosize=1 && ended=0 || ended=$?
    if [ $ended != 1 ]; then # the device makes 1 from the kernel's 0
        echo "PROBLEM: the kernel's tests, share $1 (QEMU ended with $ended)" \
            >> "$output/kernel$1.txt"
    fi
}
for share in 1 2 3; do
    run_share $share &
done
wait
cat "$output/kernel1.txt" "$output/kernel2.txt" "$output/kernel3.txt" > "$output/kernel.txt"
echo "x86 kernel in QEMU:"
cat "$output/kernel.txt"
echo "files and streams, through the devices:"
cat "$output/files.txt" "$output/programs.txt"
echo "the BBC Micro's screens:"
cat "$output/screen.txt"
echo "typing at it in QEMU:"
cat "$output/keys_console.txt" "$output/keys_files.txt" "$output/keys_command.txt" \
    "$output/keys_programs.txt" "$output/keys_ports.txt" "$output"/keys_native?.txt
if grep -q "^PROBLEM" "$output/host.txt" "$output/kernel.txt" "$output/files.txt" "$output/keys_console.txt" \
    "$output/keys_files.txt" "$output/keys_command.txt" "$output/keys_programs.txt" \
    "$output/keys_ports.txt" "$output"/keys_native?.txt "$output/programs.txt" "$output/screen.txt"; then
    exit 1
fi
