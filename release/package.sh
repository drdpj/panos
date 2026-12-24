#!/bin/sh
# Makes the zip files of a release.
# usage: package.sh X86_FOLDER PI_FOLDER OUTPUT_FOLDER     the first two are from build.sh and build_pi.sh
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
x86=$(cd "$1" && pwd)
pi=$(cd "$2" && pwd)
mkdir -p "$3"
output=$(cd "$3" && pwd)

# These go with everything.
add_papers() {
    mkdir -p "$1/licences"
    cp "$here/QUICKSTART.md" "$here/LICENSE" "$here/NOTICE.md" "$1/"
    cp "$here/licences/"* "$1/licences/"
    cp "$here/discs/panos-1.40.dat" "$1/panos.dat"
}

pc=$output/panos-x86
add_papers "$pc"
cp "$x86/panos-x86.bin" "$here/release/start.cmd" "$here/release/start.sh" "$pc/"
chmod +x "$pc/start.sh"

card=$output/panos-raspberry-pi
add_papers "$card"
cp "$pi/card/"* "$card/"

cd "$output"
for folder in panos-x86 panos-raspberry-pi; do
    "${PYTHON:-python3}" "$here/release/zip_folder.py" "$folder"
done
