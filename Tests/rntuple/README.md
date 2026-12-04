# RNTuple output: checks and benchmarks

Scripts and ROOT macros to reproduce the correctness checks and the timings of the multithreaded RNTuple output and the live panguin display. [panguin/RNTUPLE_MOCK_TEST.md](../../panguin/RNTUPLE_MOCK_TEST.md) explains how to set up the mock data and how to use them (section 6).

| File | What it does |
|---|---|
| `run_output_checks.sh` | Analyzes the mock data with TTree output, with RNTuple output in both layouts, and with all threading options and segment files; checks that every TTree value is in the RNTuples, that the histograms are identical, that the threading options and segment files change nothing, and that panguin draws the same plots. A few minutes. |
| `run_event_rate.sh` | Event rate (total and event loop) of TTree and RNTuple output, with and without histograms. |
| `run_live_panguin.sh` | Effect of segment files and of a live panguin display on `qwparity`, and panguin's update delay and redraw time. Needs a display. |
| `run_memory_vs_disk.sh` | TTree files on disk, a TMapFile in shared memory, and RNTuples on disk, on a RAM disk and in segment files. |
| `compare_ttree_rntuple.C` | Checks that every TTree value of an output file is in the RNTuples of another output file of the same run. |
| `compare_rntuples.C` | Compares the RNTuples of two output files value by value; the second may have segment files. |
| `compare_objects.C` | Compares all histograms and other objects of two output files. |
| `bench_common.sh`, `summarize_runs.py`, `panguin_update_delays.py` | Shared settings and helpers. |

All scripts take their paths from environment variables (`JAPAN`, `BUILD`, `DATA`, `WORK`, `EVENTS`, `PASSES`); see `bench_common.sh`.
