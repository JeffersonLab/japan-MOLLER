#!/bin/bash
# Effect of RNTuple segment files and of a live panguin display on qwparity,
# and how quickly panguin shows new data.  All runs use RNTuple output with
# all threading options and histograms; the configurations are interleaved in
# each pass:
#   rntuple_threads          no segment files, no panguin
#   segments_5s              a segment file every 5 s, no panguin
#   segments_5s_panguin_5s   ... and panguin refreshing every 5 s
#   segments_2s_panguin_2s   a segment file every 2 s, panguin every 2 s
#
#   Tests/rntuple/run_live_panguin.sh      (100,000 events, 3 passes: about 15 min)
#
# panguin (panguin/build/panguin) opens its window on $DISPLAY (on WSL, the
# WSLg display :0).  Settings: see bench_common.sh.
EVENTS=${EVENTS:-1:100000}
PASSES=${PASSES:-3}
source "$(dirname "$0")/bench_common.sh"
PANGUIN=$JAPAN/panguin/build/panguin
[ -x "$PANGUIN" ] || { echo "No $PANGUIN: build panguin first"; exit 1; }
[ -n "$DISPLAY" ] || { echo "panguin needs a display (DISPLAY is not set)"; exit 1; }
check_setup
rm -f "$WORK/results.txt"
OUT=$WORK/out

# live TAG SEGMENT_SECONDS PANGUIN_SECONDS (0 = none)
live() {
  local tag=$1 seg=$2 pint=$3
  local opts="$ARR $THR"
  [ "$seg" != 0 ] && opts="$opts --rntuple-segment-seconds $seg"
  rm -rf "$OUT"; mkdir -p "$OUT"; rm -f "$WORK/$tag.seen"
  local pjob=""
  if [ "$pint" != 0 ]; then
    sed -e 's/\r$//' -e "s#^rootfile .*#rootfile $OUT/isu_sample_4.root#" -e "s#^watchfile.*#watchfile $pint#" \
        "$JAPAN/panguin/macros/rntuple_live_test.cfg" > "$WORK/$tag.cfg"
    ( cd "$JAPAN/panguin" && timeout 900 "$PANGUIN" -f "$WORK/$tag.cfg" -v 4 2>&1 \
        | python3 -u -c "$STAMP" > "$WORK/$tag.panguin.log" ) > /dev/null 2>&1 &
    pjob=$!
    sleep 3
  fi
  # Record when each completed segment file appears
  rm -f "$WORK/$tag.done"
  ( while [ ! -f "$WORK/$tag.done" ]; do
      for f in "$OUT"/*.rnt*.root; do
        [ -f "$f" ] && ! grep -q "$f" "$WORK/$tag.seen" 2>/dev/null && echo "$(date +%s.%N) $f" >> "$WORK/$tag.seen"
      done
      sleep 0.1
    done ) &
  local watcher=$!
  run_qwparity "$tag" "$OUT" $opts
  local end=$(date +%s.%N)
  if [ -n "$pjob" ]; then
    # Let panguin show the complete run, then stop it
    for i in $(seq 1 60); do grep -q 'run is complete' "$WORK/$tag.panguin.log" 2>/dev/null && break; sleep 1; done
    sleep $((pint + 3))
    local pid=$(pgrep -f "^$PANGUIN -f $WORK/$tag.cfg" | head -1)
    local pcpu="?"
    if [ -n "$pid" ]; then
      pcpu=$(awk -v hz=$(getconf CLK_TCK) '{print ($14 + $15) / hz}' /proc/$pid/stat)
      kill -TERM "$pid"
    fi
    wait "$pjob" 2>/dev/null
    touch "$WORK/$tag.seen"
    local delays=$(python3 "$HERE/panguin_update_delays.py" "$WORK/$tag.seen" "$WORK/$tag.panguin.log" "$end")
    # Append panguin's results to the last line of the results
    { head -n -1 "$WORK/results.txt"; echo "$(tail -n 1 "$WORK/results.txt") pcpu=$pcpu $delays"; } > "$WORK/results.tmp"
    mv "$WORK/results.tmp" "$WORK/results.txt"
  fi
  touch "$WORK/$tag.done"; wait "$watcher" 2>/dev/null
  rm -rf "$OUT"
}

for p in $(seq 1 $PASSES); do
  live rntuple_threads_p$p        0 0
  live segments_5s_p$p            5 0
  live segments_5s_panguin_5s_p$p 5 5
  live segments_2s_panguin_2s_p$p 2 2
done
echo
python3 "$HERE/summarize_runs.py" "$WORK/results.txt"
