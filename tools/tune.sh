#!/bin/bash
# How hard every level may be: tools/tune.sh [from] [to] [seeds]; several levels at a time.
cd "$(dirname "$0")/.."
E=${HEADCOUNT_EXE:-bin/msvc/Headcount.exe}
[ -x "$E" ] || E=bin/linux/Headcount
T=$(mktemp -d)
seq ${1:-1} ${2:-20} | xargs -P ${JOBS:-4} -I{} sh -c "$E --tune --level {} --seeds ${3:-6} > $T/{}.txt"
for i in $(seq ${1:-1} ${2:-20}); do cat "$T/$i.txt"; done
rm -r "$T"
