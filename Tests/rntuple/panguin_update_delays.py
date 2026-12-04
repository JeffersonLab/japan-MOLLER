#!/usr/bin/env python3
"""Delay between a segment file being complete and panguin showing it, and the
time panguin takes to redraw.

usage: panguin_update_delays.py SEGMENT_TIMES PANGUIN_LOG ANALYSIS_END_TIME

SEGMENT_TIMES: lines "<time> <path>", when each completed segment file appeared.
PANGUIN_LOG: output of panguin -v 4, with the time in front of every line.
Prints "updates=N lag=min/mean/max redraw=min/mean/max final_evt=N".
"""
import re
import statistics
import sys

seen = sorted(float(l.split()[0]) for l in open(sys.argv[1]) if l.strip())
end = float(sys.argv[3])
lags, redraws, final, updates, pending = [], [], None, 0, None
for line in open(sys.argv[2], errors="replace"):
    m = re.match(r"([0-9.]+) (.*)", line)
    if not m:
        continue
    t, text = float(m.group(1)), m.group(2)
    u = re.match(r"Update: \S+, (\d+) RNTuple segment files, evt (\d+) entries", text)
    if u:
        n = int(u.group(1))
        updates += 1
        final = int(u.group(2))
        # During the run, the n-th segment is the newest one shown
        if t <= end and 0 < n <= len(seen):
            lags.append(t - seen[n - 1])
        pending = t
    elif text.startswith("Updating plots") and pending is not None:
        redraws.append(t - pending)
        pending = None


def fmt(v):
    return "%.2f/%.2f/%.2f" % (min(v), statistics.mean(v), max(v)) if v else "-"


print("updates=%d lag=%s redraw=%s final_evt=%s" % (updates, fmt(lags), fmt(redraws), final))
