# Qant

A quantitative research framework for US sector securities: a Python reference
backtester, a parallel C++20 engine for large parameter sweeps (in progress),
and automated paper trading on Alpaca.

## Why

Evaluating a strategy means running it many times using parameter sweeps,
walk-forward windows, cost sensitivity, Monte Carlo simulations etc which can be taxing. The Python backtester is
correct but slow, about **979 ms per backtest** on 1,738 trading days × 9 ETFs,
or roughly 16 minutes for a 1,000-run sweep on one core. Profiling shows the
time is almost all pandas per-call overhead in a loop that can't be vectorized,
because each day's cash depends on the previous day's fills.

The ideal design here is to keep strategy research in Python and move the simulation
into a C++ engine:

- **Python** builds the target weights and handles data, labels and reporting.
- **C++** runs the day-by-day portfolio simulation: day-major arrays read
  straight from NumPy without copying, no memory allocation inside the daily
  loop, and a thread pool running many backtests at once.
- **Parity tests** check that both engines give the same results, so the fast
  engine is only trusted once it matches the reference.


#### Benchmarks and results: [docs/benchmarks.md](docs/benchmark.md)
#### C++ and Python backtester parity: [docs/parity.md](docs/parity.md)

## Architecture

```mermaid
flowchart LR
    A[Alpaca daily bars] --> B[Data pipeline<br/>cache + validation]
    B --> C[Strategies<br/>Python]
    C -->|target weights| D[Python backtester<br/>reference]
    C -->|target weights| E[C++ engine<br/>parallel sweeps]
    D --> F[Metrics, round trips,<br/>plots, evaluation]
    E --> F
    D <-.->|parity tests| E
    C --> G[Live paper bot<br/>Alpaca API]
```

## Status

IN PROGRESS currently: Weight generation using numba

Strategies beyond moving-average crossover are on hold until it's finished.

**Python research stack**
- [x] Data pipeline: Alpaca download, Parquet cache, incremental updates, validation, data-quality report
- [x] Backtester: daily simulation with next-day-open fills, commissions, slippage, cash buffer, scaled buys when cash is short, and optional whole-share sizing
- [ ] Strategies: shared interface, buy-and-hold benchmark and moving-average crossover done; mean reversion and momentum to come
- [x] Metrics: total return, CAGR, max drawdown, annualized volatility, Sharpe and Sortino ratios
- [x] Round-trip trade analysis: entries paired with exits for P&L, return and holding period per trade
- [x] Indicators: SMA, daily and trailing returns, rolling volatility
- [x] Plots: equity curves vs. benchmark, rolling volatility, drawdowns and a metrics table, plus price charts with trade markers
- [x] Baseline benchmark and profile of the Python backtester
- [ ] Weight generation using Numba
- [ ] GIL free thread pool for weight generation

**C++ engine**
- [x] CMake build, presets, Catch2 unit tests
- [x] Core types: portfolio, read-only table views over NumPy-layout data, backtest configuration
- [x] Backtest loop (target shares, order execution, daily simulation)
- [x] Python bindings (pybind11) and parity tests against the Python backtester
- [x] ThreadSanitizer in CI
- [ ] Benchmarks: speedup vs. pandas and NumPy, scaling across cores

**Evaluation and deployment**
- [ ] Walk-forward testing, parameter sweeps with pre-registered selection rules, cost sensitivity, Monte Carlo
- [ ] Live bot: scheduled paper trading on Alpaca with reconciliation, risk limits and a kill switch
- [ ] Dashboard comparing live results with the backtest
- [ ] Write-up: results, limitations and lessons learned

**Engineering**
- [x] Tests: pytest (backtester rules, missing data, look-ahead bias, metrics, round trips) and Catch2 (C++ engine)
- [x] CI: GitHub Actions runs both test suites on every push, on Linux and Windows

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
2. Install the project with its development tools: `python -m pip install -e . --group dev`
3. Copy `.env.example` to `.env` and add your Alpaca paper-trading keys
4. Install Qant Engine: `python -m pip install -e .`
5. Run it: `python -m qant.main`
6. Run the tests: `python -m pytest`

**Build C++ engine separately** (from `cpp/`)
- Windows: `cmake --workflow --preset windows-debug`
- Linux: `cmake --workflow --preset linux-debug`

Each command configures, builds and runs the C++ tests.

## Possible future extensions

- Options pricers in the dashboard: Black-Scholes and binomial (American) models, compared against each other and published values
- Small-scale live trading with real money, after the paper-trading phase