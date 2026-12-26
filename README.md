# Qant

A quantitative research framework for US sector ETFs. Strategies are written in
Python, and the portfolio simulation runs in a C++20 engine that is tested
against an independent Python reference. Parameter sweeps are in progress,
and automated paper trading on Alpaca is planned.

## Why

Evaluating a strategy means running it many times: parameter sweeps,
walk-forward windows, cost sensitivity and Monte Carlo simulations. The Python backtester is
correct but slow, about **979 ms per backtest** on 1,719 trading days × 9 ETFs,
or roughly 16 minutes for a 1,000-run sweep on one core. Profiling shows the
time is almost all pandas per-call overhead in a loop that can't be vectorized,
because each day's cash depends on the previous day's fills.

So strategy research stays in Python and the simulation moves into a C++ engine:

- **Python** builds the target weights and handles data, labels and reporting.
- **C++** runs the day-by-day portfolio simulation: day-major arrays read
  straight from NumPy without copying, and no memory allocation inside the daily
  loop.
- **Parity tests** check that both engines give the same results, so the fast
  engine is only trusted once it matches the reference.

## Results

| Engine | Median time per backtest |
|---|---|
| Python reference (pandas) | 979 ms |
| C++ engine, single thread | 0.077 ms |

The C++ time is measured inside the engine, so it leaves out the Python binding
and DataFrame conversions. Both engines make the same 110 trades, and their
equity curves differ by less than $0.00000000001.

With the simulation this fast, generating the strategy's weights became over 99%
of a parameter sweep's compute time. I dropped the C++ thread pool I had planned
and compiled the weight generation loop with Numba instead.

- Benchmarks: [docs/benchmark.md](docs/benchmark.md)
- C++ and Python parity: [docs/parity.md](docs/parity.md)

## Architecture

```mermaid
flowchart LR
    A[Alpaca daily bars] --> B[Data pipeline<br/>cache + validation]
    B --> C[Strategies<br/>Python]
    C -->|target weights| D[Python backtester<br/>reference]
    C -->|target weights| E[C++ engine<br/>fast simulation]
    D --> F[Metrics, round trips,<br/>plots, evaluation]
    E --> F
    D <-.->|parity tests| E
    C -.->|planned| G[Live paper bot<br/>Alpaca API]
```

## Status

In progress: parameter sweeps. Strategies beyond moving-average crossover are on
hold until they're finished.

**Python research stack**
- [x] Data pipeline: Alpaca download, Parquet cache, incremental updates, validation, data-quality report
- [x] Backtester: daily simulation with next-day-open fills, commissions, slippage, cash buffer, scaled buys when cash is short, and optional whole-share sizing
- [ ] Strategies: shared interface, buy-and-hold benchmark and moving-average crossover done; mean reversion and momentum to come
- [x] Metrics: total return, CAGR, max drawdown, annualized volatility, Sharpe and Sortino ratios
- [x] Round-trip trade analysis: entries paired with exits for P&L, return and holding period per trade
- [x] Indicators: SMA, daily and trailing returns, rolling volatility
- [x] Plots: equity curves vs. benchmark, rolling volatility, drawdowns and a metrics table, plus price charts with trade markers
- [x] Baseline benchmark and profile of the Python backtester
- [x] Weight generation loop compiled with Numba
- [ ] GIL-free thread pool for weight generation

**C++ engine**
- [x] CMake build, presets, Catch2 unit tests
- [x] Core types: portfolio, read-only table views over NumPy-layout data, backtest configuration
- [x] Backtest loop (target shares, order execution, daily simulation)
- [x] Python bindings (pybind11) and parity tests against the Python backtester
- [x] AddressSanitizer and UndefinedBehaviorSanitizer build in CI
- [x] Single-thread benchmark, timed inside C++
- [ ] Benchmark timed from Python, with conversions included

**Evaluation and deployment**
- [ ] Walk-forward testing, parameter sweeps with pre-registered selection rules, cost sensitivity, Monte Carlo
- [ ] Live bot: scheduled paper trading on Alpaca with reconciliation, risk limits and a kill switch
- [ ] Dashboard comparing live results with the backtest
- [ ] Write-up: results, limitations and lessons learned

**Engineering**
- [x] Tests: pytest (backtester rules, missing data, look-ahead bias, metrics, round trips) and Catch2 (C++ engine)
- [x] CI: GitHub Actions runs on every pull request and push to main: pytest on Linux, C++ tests on Linux and Windows

## Project layout

```text
src/qant/           Python package: data, strategies, backtester, metrics, plots
src/qant/strategies/
tests/              pytest test suite
cpp/                C++ engine: include/qant/, src/, tests/ (Catch2), CMakePresets.json
scripts/            one-off scripts, such as profiling
docs/               benchmarks and engine notes
config.yaml         tickers, dates, costs and strategy parameters
```

## Setup

Requires Python 3.14. The C++ engine also needs CMake 3.25+ and a C++20
compiler (MSVC, GCC or Clang).

**Build the entire project**
1. Create and activate a virtual environment:
   `py -3.14 -m venv .venv`, then `.venv\Scripts\Activate.ps1` (Windows) or `source .venv/bin/activate` (Linux/macOS)
2. Install the project, which also builds the C++ engine, with its development tools: `python -m pip install -e . --group dev`
3. Copy `.env.example` to `.env` and add your Alpaca paper-trading keys
4. Run it: `python -m qant.main`
5. Run the tests: `python -m pytest`

**Build C++ engine separately** (from `cpp/`)
- Windows: `cmake --workflow --preset windows-debug`
- Linux: `cmake --workflow --preset linux-debug`
- Linux with sanitizers: `cmake --workflow --preset linux-asan-ubsan`

Each command configures, builds and runs the C++ tests.

## Possible future extensions

- Options pricers in the dashboard: Black-Scholes and binomial (American) models, compared against each other and published values
- Small-scale live trading with real money, after the paper-trading phase