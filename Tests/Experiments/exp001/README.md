# EXP-001 — F0 candidates and octave errors

Research only: nothing here is shipped or built by CI.

1. Build: `cmake -B build-exp -DMOONTUNE_BUILD_EXPERIMENTS=ON -DCMAKE_BUILD_TYPE=Release && cmake --build build-exp --target MoonTuneExp001`
2. Run: `MoonTuneExp001 frames.csv` (default configs) and
   `EXP_BIAS_SWEEP=0,0.025,...,0.3 MoonTuneExp001 sweep.csv` (bias sweep, maxCandidates 5).
3. Metrics: `python3 metrics.py frames.csv frames.pkl summary.csv` (same for the sweep).
4. Plots: `python3 plots.py <out-dir>` (reads frames.pkl and sweep.pkl).

`report/index.html` is the report (Russian), `summary_by_signal.csv` the per-signal metrics of the sweep.
