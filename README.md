# Qant

Systematic trading research and automated paper trading for US sector ETFs.

Qant is a complete algorithmic trading pipeline. It downloads and validates
daily market data from the Alpaca API, tests rule-based strategies (trend
following, mean reversion and momentum) with a backtester that includes trading
costs, and evaluates them with walk-forward testing against a buy-and-hold
benchmark. One strategy, chosen with a rule written down before looking at the
results, is then deployed as a scheduled bot that places daily orders on an
Alpaca paper-trading account, with risk limits, logging and a dashboard
comparing live results with the backtest. A multithreaded C++ engine runs the
same simulation much faster, for large parameter sweeps.

**Status:** in progress. The Python backtester, metrics and plots are done;
strategies are on hold, currently working on the C++ engine.

- [x] Data pipeline: Alpaca download, Parquet cache, incremental updates, validation, data-quality report
- [x] Backtester: daily simulation with next-day-open fills, commissions, slippage, cash buffer, scaled buys when cash is short, and optional whole-share sizing
- [ ] Strategies: shared interface, buy-and-hold benchmark and moving-average crossover done; mean reversion and momentum in progress
- [x] Metrics: total return, CAGR, max drawdown, annualized volatility, Sharpe and Sortino ratios
- [x] Round-trip trade analysis: entries paired with exits for P&L, return and holding period per trade
- [x] Indicators: SMA, daily and trailing returns, rolling volatility
- [x] Plots: equity curves vs. benchmark, rolling volatility, drawdowns and a metrics table for any set of strategies, plus price charts with trade markers for debugging
- [x] Tests: backtester rules, missing data, look-ahead bias, Sharpe ratio and round-trip analysis (pytest)
- [ ] C++ engine: multithreaded batch backtester for parameter sweeps, called from Python through pybind11 and checked against the Python backtester with parity tests
- [ ] Evaluation: walk-forward testing, parameter sensitivity, cost sensitivity, Monte Carlo
- [ ] Live bot: scheduled paper trading on Alpaca with risk limits and a kill switch
- [ ] Monitoring: dashboard comparing live results with the backtest
- [ ] Write-up: results, limitations and lessons learned

## Project layout

```text
src/qant/          the Python package: data, strategies, backtester, metrics, plots
src/qant/strategies/
tests/             pytest test suite
scripts/           one-off scripts, such as profiling
cpp/               C++ engine (in progress)
config.yaml        tickers, dates, costs and strategy parameters
```

## Setup

Requires Python 3.14.

1. Create and activate a virtual environment:
   `py -3.14 -m venv .venv`, then `.venv\Scripts\Activate.ps1` (Windows) or `source .venv/bin/activate` (Linux/macOS)
2. Install the project with its development tools: `python -m pip install -e . --group dev`
3. Copy `.env.example` to `.env` and add your Alpaca paper-trading keys
4. Run it: `python -m qant.main`
5. Run the tests: `python -m pytest`

## Possible future extensions

- Small-scale live trading with real money, after the paper-trading phase
- Options pricing and volatility analysis (binomial, Black-Scholes, Monte Carlo, implied volatility surface)