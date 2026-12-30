"""Writes measured numbers into src/Level.cpp: the limits from tools/tune.sh, the pars from tools/par.sh.

    python tools/put_limits.py [--limits tune.txt] [--pars par.txt]

The pars are nine tenths of what the practised computer player brings home (won games only), as round figures.
@author Rene Weller
"""
import argparse
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FILE = os.path.join(ROOT, 'src', 'Level.cpp')
o = argparse.ArgumentParser()
o.add_argument('--limits')
o.add_argument('--pars')
o = o.parse_args()

text = open(FILE, encoding='utf-8').read()
found = list(re.finditer(r'\.tuned\( ([\d.]+)f, ([\d.]+)f, (\d+), (\d+), (\d+) \)', text))
rows = [list(m.groups()) for m in found]
if o.limits:
    for line in open(o.limits, encoding='utf-8'):
        m = re.match(r'\s*(\d+) .*casual\s+([\d.]+)\s+good\s+([\d.]+)', line)
        if m:
            rows[int(m[1]) - 1][0:2] = [m[2], m[3]]
if o.pars:
    for line in open(o.pars, encoding='utf-8'):
        m = re.match(r'\s*(\d+) .*?(easy|normal|hard)\s+(\d+)\s+(\d+)', line)
        if m and int(m[1]) <= len(rows) and int(m[3]) > 0:
            v = int(int(m[4]) * 0.9)
            step = 5 if v < 200 else 25 if v < 2000 else 100
            rows[int(m[1]) - 1][2 + ('easy', 'normal', 'hard').index(m[2])] = str(max(5, v // step * step))
for m, r in reversed(list(zip(found, rows))):
    text = text[:m.start()] + '.tuned( %sf, %sf, %s, %s, %s )' % tuple(r) + text[m.end():]
open(FILE, 'w', encoding='utf-8', newline='\n').write(text)
print(len(rows), 'levels')
