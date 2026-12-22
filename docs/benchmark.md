# Benchmarks

Performance measurements for the Qant backtesters. Every result records what was run, on what
hardware, and at which commit, so it can be reproduced and compared over time.

## How to reproduce

```powershell
python scripts/profile_backtest.py
python scripts/profile_backtest_cpp.py
```

Method used for every timing below:

- Data and target weights are built once, before timing; only `run_backtest(...)` is timed.
- One untimed warm-up run, then 10 timed runs in the same process, measured with `time.perf_counter()` (Python) / `std::chrono::steady_clock` (C++).
- The **median** is the headline number (robust to one-off slow runs); the minimum is the best case.
- Profiles are taken with `cProfile` around a single `run_backtest` call and viewed with `snakeviz`.
  Profiling slows the code down roughly 3–4×, so profiles are used for proportions only, never for timings.

## Environment

| Item | Value |
|---|---|
| CPU | AMD Ryzen AI 7 350, 8 / 16 |
| RAM | 32 GB at 5600 MT/s |
| OS | Windows: 26H2 |
| Python | 3.14.10 |
| pandas | 3.1.1 |
| NumPy | 2.5.5 |
| Commit | c75be3c |

## Scenario

| Item | Value |
|---|---|
| Strategy | Moving-average crossover, 50/200 |
| Universe | 9 US sector ETFs (XLK, XLF, XLE, XLV, XLI, XLY, XLP, XLU, XLB) |
| Period | 2019-12-30 to *(pinned end date: fill in)*, the same range for both engines |
| Trading days | 1,719 |
| Starting cash | $10,000 (from `config.yaml`) |
| Costs | slippage: 0.05% (`0.0005`), commission: $0.00 per trade (from `config.yaml`) |
| Cash buffer | 2% (from `config.yaml`) |
| Share sizing | fractional (`whole_share_sizing=False`) |

## Results

### Python backtester (pandas, day-by-day loop): 2026-12-20

| Statistic | Time |
|---|---|
| **Median** | **979 ms** |
| Minimum | 922 ms |
| Maximum | 1,088 ms |
| Mean | 983 ms |
| Per simulated day | ≈ 0.57 ms |

At this speed, a 1,000-run parameter sweep on one core takes roughly 16 minutes.

### C++ backtester (`qant._engine`, single thread, timed inside C++): 2026-12-20

| Statistic | Time |
|---|---|
| **Median** | **0.077 ms** |
| Minimum | 0.077 ms |
| Maximum | 0.088 ms |
| Mean | 0.079 ms |
| Per simulated day | ≈ 45 ns |

At the mean speed (0.079 ms), a 1,000-run parameter sweep on one core takes roughly 79 ms of engine time
(about 13,000 backtests per second). This is the engine alone, timed inside C++: it excludes the Python
binding and the DataFrame conversions, and the weight generation that a real sweep also needs.

**Open question:** the first C++ measurement (2026-12-12, 1,748 days) was 0.053 ms, ≈ 30 ns per day; this
one is ≈ 45 ns per day, about 1.5× slower on a similar amount of data. To check: the build type (Release?),
and any work added to `run` since (input validation, the weight checks).

### Profile: where the time goes (Python baseline)

| Function | Share of `run_backtest` |
|---|---|
| `Portfolio.value` | ~63% |
| └─ `Portfolio.position_values` | ~59% |

Inside `position_values`, nearly all of the time is pandas indexing: the boolean filter of held
shares (`shares[shares != 0]`) and the label lookup of their prices (`prices[held.index]`).

**Finding:** almost all of the time is pandas' per-call overhead (type checks, label alignment, new
Series objects) on 9-element objects, not arithmetic. `Portfolio.value` is called several times per
simulated day, and each call filters the holdings and looks prices up by label. The backtest is
path-dependent (each day's cash depends on the previous day's fills), so it cannot be vectorized
across days; this per-step overhead is what a compiled engine removes.

## Comparison plan

All rows use the scenario above and the same timing method. Every engine must match the pandas
baseline's results (parity tests) before its timing counts.

| Engine | Median | Speedup vs pandas | Status |
|---|---|---|---|
| Python, pandas loop | 979 ms | 1× | baseline |
| Python, NumPy arrays inside the loop | — | — | planned |
| Python, Numba-compiled loop | — | — | planned (optional) |
| C++ engine, single thread (timed inside C++) | 0.077 ms | ≈ 12,700× | measured |
| C++ engine via `qant.engine.run_backtest` (timed from Python, conversions included) | — | — | planned: the fair headline comparison |
| C++ batch engine, N threads (1,000-run sweep) | — | — | deferred: weight generation is ≈ 99.7% of a sweep (see `design-decisions.md`, 10.1) |

## History

| Date | Commit | Change | Median |
|---|---|---|---|
| 2026-11-30 | c75be3c | Baseline: pandas day-by-day loop | 945 ms |
| 2026-12-12 | 204ff15 | C++ engine, single thread (1,748 days, 9 symbols) | 0.053 ms |
| 2026-12-20 | 55be171 | Both engines re-measured on the same pinned range (1,719 days); Python script's ms label fixed | Python 979 ms / C++ 0.077 ms |