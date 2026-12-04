#!/bin/bash
# Check that the RNTuple output holds the same data as the TTree output, and
# that the threading options and RNTuple segment files don't change it.
#
#   Tests/rntuple/run_output_checks.sh          (10,000 events, a few minutes)
#   EVENTS=1:100000 Tests/rntuple/run_output_checks.sh
#
# Settings: see bench_common.sh.  KEEP=1 keeps the output files in $WORK/checks.
EVENTS=${EVENTS:-1:10000}
source "$(dirname "$0")/bench_common.sh"
check_setup
OUT=$WORK/checks
rm -rf "$OUT" "$WORK/results.txt"
F=isu_sample_4.root

echo "== Analyses"
run_qwparity ttree           "$OUT/ttree"
run_qwparity rntuple_values  "$OUT/rntuple_values"  --enable-rntuples --disable-trees
run_qwparity rntuple_arrays  "$OUT/rntuple_arrays"  $ARR
run_qwparity rntuple_threads "$OUT/rntuple_threads" $ARR $THR --rntuple-segment-seconds 2

passed=0; failed=0
# check DESCRIPTION PASS_REGEX command...: run a comparison, show its summary
check() {
  local what=$1 pattern=$2; shift 2
  local log=$WORK/check_$((passed + failed)).log
  "$@" > "$log" 2>&1
  if grep -q -E "$pattern" "$log"; then
    passed=$((passed + 1)); echo "PASS  $what"
  else
    failed=$((failed + 1)); echo "FAIL  $what (details: $log)"
  fi
  grep -E '^(TOTAL|Histograms:|segment files:|PLOT lines)' "$log" | sed 's/^/        /'
}
mac() { root -l -b -q "$HERE/$1"; }

echo "== Comparisons"
check "every TTree value is in the RNTuples (one field per value)" \
  'TOTAL: [0-9]+ TTree values checked; 0 differing values in 0 columns; 0 values \(0 columns\)' \
  mac "compare_ttree_rntuple.C(\"$OUT/ttree/$F\",\"$OUT/rntuple_values/$F\")"
check "every TTree value is in the RNTuples (one array per channel)" \
  'TOTAL: [0-9]+ TTree values checked; 0 differing values in 0 columns; 0 values \(0 columns\)' \
  mac "compare_ttree_rntuple.C(\"$OUT/ttree/$F\",\"$OUT/rntuple_arrays/$F\")"
check "histograms of the TTree and RNTuple runs are identical" '^-- OK' \
  mac "compare_objects.C(\"$OUT/ttree/$F\",\"$OUT/rntuple_arrays/$F\")"
check "threading options and segment files: RNTuples identical" 'TOTAL .* -- OK' \
  mac "compare_rntuples.C(\"$OUT/rntuple_arrays/$F\",\"$OUT/rntuple_threads/$F\")"
check "threading options and segment files: histograms identical" '^-- OK' \
  mac "compare_objects.C(\"$OUT/rntuple_arrays/$F\",\"$OUT/rntuple_threads/$F\")"

PANGUIN=$JAPAN/panguin/build/panguin
if [ -x "$PANGUIN" ]; then
  # panguin plots of the single file and of the segment files
  panguin_plots() {
    sed -e 's/\r$//' -e "s#^rootfile .*#rootfile $1#" "$JAPAN/panguin/macros/rntuple_mock_test.cfg" > "$WORK/$2.cfg"
    echo "plotsdir $WORK" >> "$WORK/$2.cfg"
    ( cd "$JAPAN/panguin" && "$PANGUIN" -f "$WORK/$2.cfg" -P -v 1 > "$WORK/$2.log" 2>&1 )
    grep '^PLOT' "$WORK/$2.log"
  }
  compare_plots() {
    panguin_plots "$OUT/rntuple_arrays/$F" plots_single > "$WORK/plots_single.txt"
    panguin_plots "$OUT/rntuple_threads/$F" plots_segments > "$WORK/plots_segments.txt"
    local n=$(wc -l < "$WORK/plots_single.txt")
    echo "PLOT lines $n / $(wc -l < "$WORK/plots_segments.txt"), differences $(diff "$WORK/plots_single.txt" "$WORK/plots_segments.txt" | grep -c '^[<>]')"
  }
  check "panguin plots of the segment files and the single file are identical" \
    'PLOT lines ([1-9][0-9]*) / \1, differences 0' compare_plots
  rm -f "$WORK"/summaryPlots_*.pdf
else
  echo "SKIP  panguin plots (no $PANGUIN)"
fi

[ "${KEEP:-0}" = 1 ] || rm -rf "$OUT"
echo "== $passed passed, $failed failed"
[ $failed = 0 ]
