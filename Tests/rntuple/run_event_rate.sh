#!/bin/bash
# Event rate of qwparity with TTree output and with RNTuple output (one array
# per channel, zstd 1, all threading options), with and without histograms.
# The configurations are interleaved in each pass, so that changes in the
# machine's speed affect all of them alike.
#
#   Tests/rntuple/run_event_rate.sh        (100,000 events, 4 passes: about 40 min)
#   EVENTS=1:20000 PASSES=1 Tests/rntuple/run_event_rate.sh
#
# Settings: see bench_common.sh.
EVENTS=${EVENTS:-1:100000}
PASSES=${PASSES:-4}
source "$(dirname "$0")/bench_common.sh"
check_setup
rm -f "$WORK/results.txt"
OUT=$WORK/out

for p in $(seq 1 $PASSES); do
  run_qwparity ttree_histos_off_p$p   "$OUT" --disable-histos;        rm -rf "$OUT"
  run_qwparity rntuple_histos_off_p$p "$OUT" $ARR $THR --disable-histos; rm -rf "$OUT"
  run_qwparity ttree_histos_on_p$p    "$OUT";                         rm -rf "$OUT"
  run_qwparity rntuple_histos_on_p$p  "$OUT" $ARR $THR;               rm -rf "$OUT"
done
echo
python3 "$HERE/summarize_runs.py" "$WORK/results.txt"
