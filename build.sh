#!/bin/sh
# Builds the C twice from the same source, as an ordinary program and as an x86 kernel. Then test.sh
# runs the tests in both, and types at the kernel.
# usage: build.sh OUTPUT_FOLDER [build]     with "build" it doesn't run the tests
# Needs gcc, qemu-system-i386 and Python. QEMU and PYTHON can say where the last two are.
set -e
here=$(dirname "$0")
output=$1
part=${2:-all}
mkdir -p "$output"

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
    "$here"/io/*.c "$here"/disc/*.c "$here"/native/*.c | grep -v -e /host.c -e /arm_ -e /a64_)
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
native=$(ls "$here"/native/*.c | grep -v -e /arm_ -e /a64_ -e /x86_start)
compile "$output/host" "$warnings" "$here"/programs/*.c "$here"/io/*.c $system "$here"/disc/*.c $native \
    "$here/tests/disc/image.c" "$here/tests/programs/run_tool.c" "$here/tests/programs/no_native.c"
gcc -o "$output/run_tool" $(objects "$output/host" $tests "$here"/panos/*.c "$here"/cpu/*.c \
    "$here"/programs/*.c "$here"/io/*.c $system "$here"/disc/*.c $native image.c run_tool.c no_native.c)
gcc $warnings -o "$output/screen_tool" "$here/tests/screen/screen_tool.c" "$here"/io/*.c

# The rest of the kernel.
gcc -m32 -c "$here/x86/boot.S" -o "$output/boot.S.o"
gcc -m32 -c "$here/native/x86_start.S" -o "$output/x86_start.S.o"
wait $kernel
case $(ld --help | grep "supported emulations") in
*i386pe*) emulation="-m i386pe --image-base 0" ;; # MinGW
*) emulation="-m elf_i386" ;;
esac
ld $emulation -T "$here/x86/kernel.ld" -e start -o "$output/kernel.exe" \
    "$output/boot.S.o" "$output/x86_start.S.o" $(objects "$output" $sources)
objcopy -O binary "$output/kernel.exe" "$output/panos-x86.bin"

if [ "$part" = build ]; then
    exit
fi
sh "$here/test.sh" "$output"
