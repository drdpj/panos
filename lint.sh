#!/bin/sh
# Lays out the C, and checks it against the rules in STYLE.md.
# usage: lint.sh [--check]     --check changes nothing, and fails if the layout is wrong
# Needs clang-format, clang-tidy, ruff and gcc.
set -e
cd "$(dirname "$0")"

longest_file=320
sources=$(ls panos/*.c cpu/*.c programs/*.c io/*.c system/*.c disc/*.c native/*.c x86/*.c tests/*.c tests/disc/*.c tests/programs/*.c tests/screen/*.c \
    tests/real/*.c tests/native/*.c)
written="$sources $(ls pi/*.c pi/*.h panos/*.h cpu/*.h programs/*.h io/*.h system/*.h hardware/*.h disc/*.h native/*.h x86/*.h tests/*.h tests/disc/*.h | grep -v -e vectors.h -e _names.h -e error_file.h -e file_tree.h -e io_shapes.h)"

case $1 in
--check)
    clang-format --dry-run --Werror $written
    ruff format --quiet --check .
    ;;
*)
    # Only the files that need it are written.
    for file in $(clang-format --dry-run $written 2>&1 | sed -n 's/^\([^ :]*\.[ch]\):.*warning.*/\1/p' | sort -u); do
        clang-format -i "$file"
    done
    ruff format --quiet .
    ;;
esac

# Files that are too long.
wc -l $written | awk -v longest=$longest_file \
    '$2 != "total" && $1 > longest { print $2 " has " $1 " lines"; bad = 1 } END { exit bad }'

# Mistakes. The kernel's flags are for x86. The files that use a C library need that library, and
# those with the recordings are long lists, so only the compiler checks them.
headers=$(gcc -print-file-name=include)
flags="-std=c11 -Wall -Wextra -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes"
freestanding="$flags --target=i686-elf -march=i686 -ffreestanding -nostdinc -isystem $headers"
for_pi="$flags -ffreestanding -nostdinc -isystem $headers"
recordings=$(grep -l '_vectors.h"' tests/*.c)
others="tests/host.c $(ls tests/disc/*.c tests/programs/*.c tests/screen/*.c tests/real/*.c tests/native/*.c) $recordings"
export freestanding for_pi
# The Pi's files are looked at as AArch64 code, but for the one that is only for 32 bits.
for source in pi/*.c native/arm_start.c native/a64_start.c; do
    case $source in
    *32.c | *arm_start.c) echo "$source --target=arm-none-eabi -mcpu=arm1176jzf-s" ;;
    *) echo "$source --target=aarch64-none-elf -mgeneral-regs-only" ;;
    esac
done | xargs -P 9 -n 3 sh -c '
        timeout 60 clang-tidy --quiet "$0" -- $for_pi "$@" 2>/dev/null ||
            { echo "lint: $0 failed, or took more than a minute"; exit 1; }'
for source in $sources; do
    case " $(echo $others) native/arm_start.c native/a64_start.c " in *" $source "*) ;; *) echo "$source" ;; esac
done | xargs -P 9 -n 1 sh -c '
        timeout 60 clang-tidy --quiet "$0" -- $freestanding 2>/dev/null ||
            { echo "lint: $0 failed, or took more than a minute"; exit 1; }'
echo $others | xargs -P 9 -n 1 gcc $flags -Werror -fsyntax-only
echo "lint: no problems"
