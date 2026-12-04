#!/usr/bin/env python3
"""Summarize the results of the RNTuple benchmark scripts.

usage: summarize_runs.py RESULTS_FILE

Each line of RESULTS_FILE is "<config>_p<pass> key=value ...", as written by
run_qwparity in bench_common.sh (and extended by run_live_panguin.sh).
Prints one row per configuration, in the order of their first runs, with the
mean and standard deviation over the passes.
"""
import collections
import re
import statistics
import sys

rows = collections.OrderedDict()
for line in open(sys.argv[1]):
    if not line.strip():
        continue
    tag = line.split()[0].rsplit("_p", 1)[0]
    rows.setdefault(tag, []).append(dict(re.findall(r"(\w+)=(\S+)", line)))


def ms(values, fmt="%.1f"):
    values = [float(v) for v in values]
    if len(values) == 1:
        return fmt % values[0]
    return (fmt + " +- " + fmt) % (statistics.mean(values), statistics.stdev(values))


print("%-26s %4s %15s %15s %13s %13s %10s %7s %8s" % (
    "configuration", "runs", "total s", "event loop s", "evt/s total", "evt/s loop", "CPU s", "RSS GB", "out GB"))
for tag, runs in rows.items():
    ok = all(r.get("rc") == "0" and r.get("fatal", "0") == "0" for r in runs)
    events = float(runs[0].get("events") or 0) or 1
    print("%-26s %4d %15s %15s %13s %13s %10s %7.2f %8.2f%s" % (
        tag, len(runs),
        ms([r["wall"] for r in runs]), ms([r["loop"] for r in runs]),
        ms([events / float(r["wall"]) for r in runs], "%.0f"),
        ms([events / float(r["loop"]) for r in runs if float(r["loop"]) > 0], "%.0f"),
        ms([r["cpu"] for r in runs], "%.0f"),
        max(float(r["maxrss_kb"]) for r in runs) / 1e6,
        float(runs[0]["bytes"]) / 1e9,
        "" if ok else "  FAILED RUNS"))

panguin = [(tag, r) for tag, runs in rows.items() for r in runs if "pcpu" in r]
if panguin:
    print("\npanguin during the runs (lag: time from a segment file being complete to"
          " panguin showing it; redraw: time to redraw the page; min/mean/max in s):")
    for tag, r in panguin:
        print("  %-26s CPU %6s s, %3s updates, lag %s, redraw %s, final evt entries %s" % (
            tag, r.get("pcpu"), r.get("updates"), r.get("lag"), r.get("redraw"), r.get("final_evt")))
