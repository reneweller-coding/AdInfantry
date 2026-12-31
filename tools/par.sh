#!/bin/bash
# The balance table of every level, several levels at a time: tools/par.sh [seeds]
cd "$(dirname "$0")/.."
E=${ADINFANTRY_EXE:-bin/msvc/AdInfantry.exe}
[ -x "$E" ] || E=bin/linux/AdInfantry
T=$(mktemp -d)
seq 1 22 | xargs -P ${JOBS:-14} -I{} sh -c "timeout 170 $E --par --level {} --seeds ${1:-6} > $T/{}.txt"
head -1 "$T/1.txt"
for i in $(seq 1 22); do tail -n +2 "$T/$i.txt"; done
rm -r "$T"
