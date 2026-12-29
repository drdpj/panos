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
for_32_real="--target=arm-none-eabi -mcpu=arm1176jzf-s -marm -mfpu=vfpv2 -mfloat-abi=softfp"
for_64_real="--target=aarch64-none-elf -mcpu=cortex-a53"

shared=$(ls "$here"/system/*.c "$here"/tests/*.c "$here"/panos/*.c "$here"/cpu/*.c "$here"/programs/*.c \
    "$here"/io/*.c "$here"/disc/*.c | grep -v /host.c)

# The library for native programs can use them.
library=$(ls "$here"/native/lib*.c "$here"/native/pascal_*.c)
native=$(ls "$here"/native/*.c | grep -v -e /lib -e /pascal_ -e /x86_ -e /arm_ -e /a64_)

# build BITS OTHER_BITS TARGET START FLAGS FLAGS_FOR_LIBRARY
build() {
    folder=$output/$1
    sources="$shared $native $(ls "$here"/native/$3_*.c "$here"/pi/*.c | grep -v "memory$2")"
    mkdir -p "$folder"
    CC=${CLANG:-clang} "${PYTHON:-python3}" "$here/compile.py" "$folder" "$warnings $kernel_flags $5" $sources
    CC=${CLANG:-clang} "${PYTHON:-python3}" "$here/compile.py" "$folder" "$warnings $kernel_flags $6" $library
    "${CLANG:-clang}" $5 -c "$here/pi/boot$1.S" -o "$folder/boot.o"
    "${CLANG:-clang}" $5 -c "$here/native/$3_start.S" -o "$folder/start.o"
    "${CLANG:-clang}" $5 -c "$here/pi/support$1.S" -o "$folder/support.o"
    objects="$folder/boot.o $folder/start.o $folder/support.o"
    for source in $sources $library; do
        objects="$objects $folder/${source##*/}.o"
    done
    "${LLD:-ld.lld}" --defsym=kernel_start=$4 -T "$here/pi/kernel.ld" -e start -o "$folder/kernel.elf" $objects
    "${OBJCOPY:-llvm-objcopy}" -O binary "$folder/kernel.elf" "$folder/kernel.img"
}

build 32 64 arm 0x8000 "$for_32" "$for_32_real"
build 64 32 a64 0x80000 "$for_64" "$for_64_real"
mkdir -p "$output/card"
cp "$output/32/kernel.img" "$output/card/kernel.img"
cp "$output/32/kernel.img" "$output/card/kernel7.img"
cp "$output/64/kernel.img" "$output/card/kernel8.img"
cp "$here/pi/config.txt" "$here/pi/cmdline.txt" "$output/card/"
