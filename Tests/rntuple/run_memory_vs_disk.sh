#!/bin/bash
# Writing to memory or to disk: qwparity with TTree files on disk (also saved
# every 1000 fills, so that they can be read during the run), with a TMapFile
# in shared memory (TTrees with a 1000-entry circular buffer, and the
# histograms; no file on disk), and with RNTuples on disk, on a RAM disk and
# in segment files.  All with histograms; the configurations are interleaved
# in each pass.
#
#   Tests/rntuple/run_memory_vs_disk.sh    (100,000 events, 3 passes: about 60 min)
#
# RAMDISK is a RAM-backed directory (default /dev/shm) with room for about
# 8 GB.  The map file is created in $RAMDISK/rntuple_bench_map, so that the
# map file of a running online analysis is not touched.  Settings: see
# bench_common.sh.
EVENTS=${EVENTS:-1:100000}
PASSES=${PASSES:-3}
RAMDISK=${RAMDISK:-/dev/shm}
source "$(dirname "$0")/bench_common.sh"
check_setup
rm -f "$WORK/results.txt"
OUT=$WORK/out
MAPDIR=$RAMDISK/rntuple_bench_map
RAMOUT=$RAMDISK/rntuple_bench_out

# bench TAG DIR options...: run, count the map file into the output size, clean up
bench() {
  local tag=$1 dir=$2; shift 2
  rm -rf "$MAPDIR"; mkdir -p "$MAPDIR"
  run_qwparity "$tag" "$dir" "$@"
  local map=$(du -sb "$MAPDIR" | cut -f1)
  if [ "$map" -gt 4096 ]; then
    local bytes=$(sed -n '$ s/.* bytes=\([0-9]*\).*/\1/p' "$WORK/results.txt")
    sed -i "\$ s/ bytes=[0-9]*/ bytes=$((bytes + map))/" "$WORK/results.txt"
  fi
  rm -rf "$dir" "$MAPDIR"
}

for p in $(seq 1 $PASSES); do
  bench ttree_disk_p$p          "$OUT"
  bench ttree_disk_saved_p$p    "$OUT" --mapfile-update-interval 1000
  bench mapfile_p$p             "$OUT" --enable-mapfile --mapfile-dir "$MAPDIR" --mapfile-update-interval 1000 --circular-buffer 1000
  bench rntuple_disk_p$p        "$OUT" $ARR
  bench rntuple_threads_disk_p$p "$OUT" $ARR $THR
  bench rntuple_threads_ram_p$p "$RAMOUT" $ARR $THR
  bench rntuple_threads_seg_p$p "$OUT" $ARR $THR --rntuple-segment-seconds 5
done
echo
python3 "$HERE/summarize_runs.py" "$WORK/results.txt"
echo "(out GB: the files written; for the map file, the size of the map file)"
