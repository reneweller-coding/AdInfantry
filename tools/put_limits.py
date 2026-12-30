"""Writes measured numbers into src/Level.cpp: the limits from tools/tune.sh, what the stars ask for from tools/par.sh.

    python tools/put_limits.py [--limits tune.txt] [--par par.txt]

The second star: about as many fallen as the practised computer player has in the middle of its games. The third: what it
reaches in every other of its games (a time or a number of runners: the other way round). Round figures.
@author Rene Weller
"""
import argparse
import math
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FILE = os.path.join(ROOT, 'src', 'Level.cpp')
GRADES = ('easy', 'normal', 'hard')


def rounded(v, up):
    """A figure people like: steps of 1, 5, 10, 50, 100 ... @param v the number @param up round up instead of down"""
    step = 1 if v < 20 else 5 if v < 100 else 10 if v < 400 else 50 if v < 2000 else 100 if v < 10000 else 500
    return int((math.ceil if up else math.floor)(v / step) * step)


o = argparse.ArgumentParser()
o.add_argument('--limits')
o.add_argument('--par')
o = o.parse_args()
text = open(FILE, encoding='utf-8').read()
found = list(re.finditer(r'\.tuned\( ([\d.]+)f, ([\d.]+)f, ([\d.]+)f, (\d+), (\d+), (\d+), (\d+), (\d+), (\d+) \)', text))
rows = [list(m.groups()) for m in found]
if o.limits:
    for line in open(o.limits, encoding='utf-8'):
        m = re.match(r'\s*(\d+) .*?casual\s+([\d.]+)\s+good\s+([\d.]+)\s+duo\s+([\d.]+)', line)
        if m:
            rows[int(m[1]) - 1][0:3] = [m[2], m[3], m[4]]
if o.par:
    for line in open(o.par, encoding='utf-8'):
        m = re.match(r'\s*(\d+) .*?(easy|normal|hard)\s+\|\s*(?P<won>\d+)\s+(?P<left>\d+)\s+\d+\s+(?P<fallen>\d+)\s+\d+\s+\d+s\s+\S+\s+(?P<task>no strike|\w+)\s+\d+\s+(?P<middle>\d+)', line)
        if not m or int(m[1]) > len(rows) or int(m['won']) == 0:
            continue
        g, task = GRADES.index(m[2]), m['task']
        middle = int(m['middle'])
        row = rows[int(m[1]) - 1]
        row[3 + g] = str(max(3, rounded(max(1.1 * int(m['fallen']), int(m['left']) * (0.02 if g == 0 else 0.01)), True)))
        if task in ('time', 'giant'):
            goal = max(5, math.ceil(1.03 * middle / 5) * 5)
        elif task == 'runners':
            goal = middle if middle < 20 else rounded(middle, True)
        elif task == 'no strike':
            goal = 0
        elif task == 'barriers':
            goal = middle
        else:
            goal = max(1, rounded(0.97 * middle, False))
        row[6 + g] = str(goal)
for m, r in reversed(list(zip(found, rows))):
    text = text[:m.start()] + '.tuned( %sf, %sf, %sf, %s, %s, %s, %s, %s, %s )' % tuple(r) + text[m.end():]
open(FILE, 'w', encoding='utf-8', newline='\n').write(text)
print(len(rows), 'levels')
