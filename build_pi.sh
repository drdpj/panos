#!/bin/sh
# Builds the kernel for the Raspberry Pi: kernel.img and kernel7.img, which are the same 32-bit code,
# and kernel8.img, which is AArch64.
# usage: build_pi.sh OUTPUT_FOLDER
# Needs Clang and its linker, and Python. CLANG, LLD, OBJCOPY and PYTHON can say where they are.
set -e
here=$(dirname "$0")
output=$1
mkdir -p "$output"

warnings="-std=c11 -O2 -Wall -Wextra -Wshadow -Wconversion -Werror"
kernel_flags="-ffreestanding -fno-stack-protector -fno-pic -fno-asynchronous-unwind-tables
    -fno-omit-frame-pointer -fno-optimize-sibling-calls"
# The first Pi's processor can't do more than this, and the later ones can do all of it.
for_32="--target=arm-none-eabi -mcpu=arm1176jzf-s -marm -mfloat-abi=soft"
# An interrupt doesn't keep the registers for floating point, so nothing may use them.
for_64="--target=aarch64-none-elf -mcpu=cortex-a53 -mgeneral-regs-only"

shared=$(ls "$here"/system/*.c "$here"/tests/*.c "$here"/panos/*.c "$here"/cpu/*.c "$here"/programs/*.c \
    "$here"/io/*.c "$here"/disc/*.c | grep -v /host.c)

# build BITS OTHER_BITS START FLAGS
build() {
    folder=$output/$1
    sources="$shared $(ls "$here"/pi/*.c | grep -v "memory$2")"
    mkdir -p "$folder"
    CC=${CLANG:-clang} "${PYTHON:-python3}" "$here/compile.py" "$folder" "$warnings $kernel_flags $4" $sources
    "${CLANG:-clang}" $4 -c "$here/pi/boot$1.S" -o "$folder/boot.o"
    objects=$folder/boot.o
    for source in $sources; do
        objects="$objects $folder/${source##*/}.o"
    done
    "${LLD:-ld.lld}" --defsym=kernel_start=$3 -T "$here/pi/kernel.ld" -e start -o "$folder/kernel.elf" $objects
    "${OBJCOPY:-llvm-objcopy}" -O binary "$folder/kernel.elf" "$folder/kernel.img"
}

build 32 64 0x8000 "$for_32"
build 64 32 0x80000 "$for_64"
mkdir -p "$output/card"
cp "$output/32/kernel.img" "$output/card/kernel.img"
cp "$output/32/kernel.img" "$output/card/kernel7.img"
cp "$output/64/kernel.img" "$output/card/kernel8.img"
cp "$here/pi/config.txt" "$here/pi/cmdline.txt" "$output/card/"
