#!/bin/bash
# The balance table of every level, several levels at a time: tools/par.sh [seeds]
cd "$(dirname "$0")/.."
E=${HEADCOUNT_EXE:-bin/msvc/Headcount.exe}
[ -x "$E" ] || E=bin/linux/Headcount
T=$(mktemp -d)
seq 1 21 | xargs -P ${JOBS:-14} -I{} sh -c "timeout 170 $E --par --level {} --seeds ${1:-6} > $T/{}.txt"
head -1 "$T/1.txt"
for i in $(seq 1 21); do tail -n +2 "$T/$i.txt"; done
rm -r "$T"
