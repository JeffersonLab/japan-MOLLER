# Settings and helpers shared by the RNTuple benchmark and check scripts.
# Source this file; override any setting with an environment variable.
#
#   JAPAN   the japan-MOLLER source directory (default: two levels up)
#   BUILD   the build directory with qwparity (default: $JAPAN/build)
#   DATA    the directory with the mock data file QwMock_4.log (default: $JAPAN)
#   WORK    a scratch directory for the output files and logs; the runs
#           write several GB each (default: $HOME/rntuple_bench)
#   EVENTS  the event range to analyze (default set by each script)
#   PASSES  how often each configuration is run (default set by each script)

HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
JAPAN=${JAPAN:-$(cd "$HERE/../.." && pwd)}
BUILD=${BUILD:-$JAPAN/build}
DATA=${DATA:-$JAPAN}
WORK=${WORK:-$HOME/rntuple_bench}

# RNTuple output: one array field per channel, fast compression
ARR="--enable-rntuples --disable-trees --rntuple-channel-arrays --rntuple-compression-level 1"
# All threading options
THR="--rntuple-writer-thread --async-histograms --histogram-threads 2 --pipeline --pattern-thread"

# Prefix every line with the time, to measure the event loop from the log
STAMP='import sys,time
for line in sys.stdin:
    sys.stdout.write("%.3f %s" % (time.time(), line)); sys.stdout.flush()'

check_setup() {
  local ok=1
  [ -x "$BUILD/qwparity" ] || { echo "No qwparity in BUILD=$BUILD"; ok=0; }
  [ -f "$DATA/QwMock_4.log" ] || { echo "No QwMock_4.log in DATA=$DATA (see panguin/RNTUPLE_MOCK_TEST.md, step 2)"; ok=0; }
  [ -f "$JAPAN/blueR4new.slope.root" ] || { echo "No $JAPAN/blueR4new.slope.root: analyze the mock data once first (panguin/RNTUPLE_MOCK_TEST.md, step 3)"; ok=0; }
  [ -x /usr/bin/time ] || { echo "GNU time (/usr/bin/time) is needed"; ok=0; }
  command -v python3 > /dev/null || { echo "python3 is needed"; ok=0; }
  command -v root > /dev/null || { echo "root is needed (source thisroot.sh)"; ok=0; }
  [ $ok = 1 ] || exit 1
  mkdir -p "$WORK"
  # Every run reads and rewrites the slope file of the LinRegBlue corrector:
  # start every run from the same one, and restore it at the end
  cp -p "$JAPAN/blueR4new.slope.root" "$WORK/slope_saved.root"
  trap 'cp -p "$WORK/slope_saved.root" "$JAPAN/blueR4new.slope.root"' EXIT
  echo "japan-MOLLER: $(cd "$JAPAN" && git log --oneline -1 2>/dev/null)"
  echo "build: $BUILD; data: $DATA; work: $WORK; events: $EVENTS"
}

# run_qwparity TAG OUTPUT_DIR [qwparity options...]
# Analyzes run 4 into OUTPUT_DIR and appends one line to $WORK/results.txt:
# rc, events, wall (total s), loop (event loop s), cpu (s), maxrss_kb, bytes
# (size of the output), fatal (number of "Fatal" messages).  The output
# directory is kept; the caller removes it.
run_qwparity() {
  local tag=$1 out=$2; shift 2
  rm -rf "$out"; mkdir -p "$out"
  cp -p "$WORK/slope_saved.root" "$JAPAN/blueR4new.slope.root"
  ( cd "$JAPAN" && /usr/bin/time -f "%e %U %S %M" -o "$WORK/$tag.time" "$BUILD/qwparity" -r 4 -e "$EVENTS" \
      --config qwparity_simple.conf --detectors mock_newdets.map --datahandlers mock_datahandlers.map \
      --data "$DATA" --rootfiles "$out" "$@" 2>&1 | python3 -u -c "$STAMP" > "$WORK/$tag.log"; exit ${PIPESTATUS[0]} )
  local rc=$?
  local e u s m
  read e u s m < <(grep -E '^[0-9.]+ [0-9.]+ [0-9.]+ [0-9]+$' "$WORK/$tag.time" | tail -1)
  local t0=$(grep -m1 'Rewinding stream' "$WORK/$tag.log" | cut -d' ' -f1)
  local t1=$(grep -m1 'Number of events processed at end of run' "$WORK/$tag.log" | cut -d' ' -f1)
  local n=$(grep -m1 'Number of events processed at end of run' "$WORK/$tag.log" | awk '{print $NF}')
  local loop=$(python3 -c "print('%.3f' % ($t1 - $t0))" 2>/dev/null || echo 0)
  local cpu=$(python3 -c "print('%.2f' % ($u + $s))" 2>/dev/null || echo 0)
  local bytes=$(du -sb "$out" | cut -f1)
  LAST_RESULT="$tag rc=$rc events=${n:-0} wall=${e:-0} loop=$loop cpu=$cpu maxrss_kb=${m:-0} bytes=$bytes fatal=$(grep -c 'Fatal' "$WORK/$tag.log")"
  echo "$LAST_RESULT" | tee -a "$WORK/results.txt"
  return $rc
}
