#!/bin/bash
# Builds for Windows and prints only what matters.
cd "$(dirname "$0")/.."
mkdir -p work
cmake --build --preset msvc --parallel 12 > work/build.log 2>&1
code=$?
grep -E "error |error:|warning C|LNK" work/build.log | grep -v third_party | sort -u | head -30
echo "build: exit $code"
exit $code
