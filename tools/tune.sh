#!/bin/bash
# How hard every level may be: tools/tune.sh [from] [to] [seeds]; several levels at a time.
cd "$(dirname "$0")/.."
E=${ADINFANTRY_EXE:-bin/msvc/AdInfantry.exe}
[ -x "$E" ] || E=bin/linux/AdInfantry
T=$(mktemp -d)
seq ${1:-1} ${2:-20} | xargs -P ${JOBS:-4} -I{} sh -c "$E --tune --level {} --seeds ${3:-6} > $T/{}.txt"
for i in $(seq ${1:-1} ${2:-20}); do cat "$T/$i.txt"; done
rm -r "$T"
