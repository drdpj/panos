#!/bin/sh
# Builds the C twice from the same source, as an ordinary program and as an x86 kernel, and runs
# the tests in both. Then it types at the kernel.
# usage: build.sh OUTPUT_FOLDER
# Needs gcc, qemu-system-i386 and Python. QEMU and PYTHON can say where the last two are.
set -e
here=$(dirname "$0")
output=$1
mkdir -p "$output"
# Some of the tests run elsewhere, so they need the whole path. Only MSYS2 has -W, for a path that Windows knows.
output=$(cd "$output" && (pwd -W 2> /dev/null || pwd))

warnings="-std=c11 -O2 -Wall -Wextra -Wshadow -Wconversion -Werror"

kernel_flags="-m32 -march=i686 -ffreestanding -fno-builtin -fno-stack-protector -fno-pic
    -fno-asynchronous-unwind-tables -fno-leading-underscore -mno-sse
    -fno-omit-frame-pointer -fno-optimize-sibling-calls"

# compile.py compiles only what has changed.   compile FOLDER FLAGS FILES
compile() {
    "${PYTHON:-python3}" "$here/compile.py" "$@"
}

# Lists the results of that.   objects FOLDER FILES
objects() {
    folder=$1
    shift
    for source in "$@"; do
        echo "$folder/${source##*/}.o"
    done
}

# The kernel. This goes on while the ordinary program is made. It has the tests too, but not host.c, which needs a C library.
sources=$(ls "$here"/x86/*.c "$here"/system/*.c "$here"/tests/*.c "$here"/panos/*.c "$here"/cpu/*.c "$here"/programs/*.c \
    "$here"/io/*.c "$here"/disc/*.c | grep -v /host.c)
compile "$output" "$warnings $kernel_flags" $sources &
kernel=$!

# The ordinary program.
compile "$output/host" "$warnings" "$here"/tests/*.c "$here"/panos/*.c "$here"/cpu/*.c
gcc -o "$output/host_tests" $(objects "$output/host" "$here"/tests/*.c "$here"/panos/*.c "$here"/cpu/*.c)
discs="$here/tests/disc/image.c $(ls "$here"/disc/*.c | grep -v /filing_)"
gcc $warnings -o "$output/disc_tool" "$here/tests/disc/disc_tool.c" $discs \
    "$here/disc/filing_error.c" "$here/panos/time_parts.c"
gcc $warnings -o "$output/file_tool" "$here/tests/disc/file_tool.c" "$here/tests/disc/file_machine.c" \
    "$here/tests/disc/stream_commands.c" $discs \
    "$here"/disc/filing_*.c "$output/host/stand_ins.c.o" $(objects "$output/host" "$here"/panos/*.c)
tests=$(ls "$here"/tests/*.c | grep -v /host.c)
system=$(ls "$here"/system/*.c | grep -v /compiler.c)
compile "$output/host" "$warnings" "$here"/programs/*.c "$here"/io/*.c $system "$here"/disc/*.c \
    "$here/tests/disc/image.c" "$here/tests/programs/run_tool.c"
gcc -o "$output/run_tool" $(objects "$output/host" $tests "$here"/panos/*.c "$here"/cpu/*.c \
    "$here"/programs/*.c "$here"/io/*.c $system "$here"/disc/*.c image.c run_tool.c)
gcc $warnings -o "$output/screen_tool" "$here/tests/screen/screen_tool.c" "$here"/io/*.c
"$output/host_tests" > "$output/host.txt" && passed=0 || passed=$?
echo "ordinary program:"
cat "$output/host.txt"

# The rest of the kernel.
gcc -m32 -c "$here/x86/boot.S" -o "$output/boot.S.o"
wait $kernel
[ $passed = 0 ]
case $(ld --help | grep "supported emulations") in
*i386pe*) emulation="-m i386pe --image-base 0" ;; # MinGW
*) emulation="-m elf_i386" ;;
esac
ld $emulation -T "$here/x86/kernel.ld" -e start -o "$output/kernel.exe" \
    "$output/boot.S.o" $(objects "$output" $sources)
objcopy -O binary "$output/kernel.exe" "$output/panos-x86.bin"

# Nine things at once: three copies of the kernel each run a share of the tests, five are typed at,
# and the devices for files are tested here. Each part's output is shown when it has ended.
for test in keys_console keys_files keys_command keys_programs keys_ports; do
    "${PYTHON:-python3}" "$here/tests/$test.py" "$output/panos-x86.bin" "$output" \
        > "$output/$test.txt" 2>&1 || echo "PROBLEM: $test" >> "$output/$test.txt" &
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
    timeout 90 "${QEMU:-qemu-system-i386}" -kernel "$output/panos-x86.bin" \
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
    "$output/keys_programs.txt" "$output/keys_ports.txt"
if grep -q "^PROBLEM" "$output/kernel.txt" "$output/files.txt" "$output/keys_console.txt" \
    "$output/keys_files.txt" "$output/keys_command.txt" "$output/keys_programs.txt" \
    "$output/keys_ports.txt" "$output/programs.txt" "$output/screen.txt"; then
    exit 1
fi
