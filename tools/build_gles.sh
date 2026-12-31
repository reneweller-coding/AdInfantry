#!/bin/bash
# The Linux program on OpenGL ES 3.0, the graphics of the Android version, to look at without a phone. In WSL, from Windows:
#   MSYS_NO_PATHCONV=1 wsl -d Ubuntu-22.04 -- bash /mnt/<this folder>/tools/build_gles.sh [PICTURE.png "OPTIONS" ...]
# Builds on WSL's own disk; then every pair of arguments is one hidden start that takes a picture.
set -e
SRC=$(cd "$(dirname "$0")/.." && pwd)
B=$HOME/build/adinfantry-gles
mkdir -p "$B"
cd "$B"
cmake -S "$SRC" -B . -DCMAKE_BUILD_TYPE=Release -DADINFANTRY_GLES=ON > cfg.log 2>&1 && make -j"${JOBS:-10}" > make.log 2>&1 || { grep -n "rror" cfg.log make.log | grep -v Werror | head -20; exit 1; }
T=$(mktemp -d)
while [ $# -gt 1 ]; do
    timeout 100 ./AdInfantry --settings-dir "$T" $2 --screenshot "$1" 2>&1 | grep -v "^MESA\|^libEGL" | head -20
    shift 2
done
rm -rf "$T"
./AdInfantry --version
