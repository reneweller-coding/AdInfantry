#!/bin/bash
# The Linux / Steam Deck program for a package. In WSL (Ubuntu 22.04: an old glibc, so that it runs on SteamOS), from Windows:
#   MSYS_NO_PATHCONV=1 wsl -d Ubuntu-22.04 -- bash /mnt/<this folder>/tools/build_linux.sh
# Builds on WSL's own disk and leaves bin/linux/Headcount (stripped); the quick suites run with it.
set -e
SRC=$(cd "$(dirname "$0")/.." && pwd)
B=$HOME/build/headcount
mkdir -p "$B" "$SRC/bin/linux"
cd "$B"
cmake -S "$SRC" -B . -DCMAKE_BUILD_TYPE=Release > cfg.log 2>&1 && make -j"${JOBS:-10}" > make.log 2>&1 || { grep -n "rror" cfg.log make.log | head -20; exit 1; }
grep -n "warning:" make.log | grep -v third_party | head -20 || true
strip -o "$SRC/bin/linux/Headcount" Headcount
T=$(mktemp -d)
for s in rules crowd settings campaign1 endless; do ./Headcount --sim --suite $s --settings-dir "$T/$s" | tail -1 & done
wait
rm -rf "$T"
"$SRC/bin/linux/Headcount" --version
