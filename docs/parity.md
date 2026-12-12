# C++ vs. Python Backtester Parity Test

This document verifies numerical parity between the pure-Python backtesting engine (`qant.backtester.run_backtest`) and the C++ `pybind11` extension (`qant._engine`, wrapped by `qant.engine.run_backtest`).

---

## Test Setup

### Dataset & Strategy
* **Date range:** `2019-12-30` to `2026-12-11` (1,748 trading days)
* **Universe (9 symbols):** `XLB`, `XLE`, `XLF`, `XLI`, `XLK`, `XLP`, `XLU`, `XLV`, `XLY`
* **Strategy:** 50/200 Moving Average Crossover (`MovingAverageCrossover(50, 200)`)

### Backtest Configuration
| Parameter | Value | Notes |
| :--- | :---: | :--- |
| `initial_cash` | `10000` | Starting portfolio value ($) |
| `cash_buffer` | `0.02` | 2% of total portfolio value kept in cash |
| `whole_share_sizing` | `False` | Fractional shares enabled |
| `slippage` | `0.0005` | 0.05% of price per trade |
| `commission` | `0.0` | $0 per trade (commission-free equity API) |

---

## Parity Results

Both engines execute identical trading logic and converge to 64-bit floating-point precision across all 1,748 trading days:

| Metric | Python | C++ | Difference |
| :--- | :---: | :---: | :---: |
| **Trade count** | `110` | `110` | `0` |
| **Final equity ($)** | `16179.618950826738` | `16179.618950826738` | `0.0` |
| **Max abs equity diff ($)** | — | — | `5.46e-12` |

### Equity Curve & Residual Plot
![Equity Curve Parity (Python vs. C++)](assets/parity_equity.png)

* The top panel overlays sparse C++ markers (`markevery=60`) directly on top of the continuous Python equity curve.
* The bottom panel plots the daily dollar residual (`C++ - Python`). The maximum difference is `5.46e-12` ($0.00000000000546), appearing in discrete floating-point ULP steps (`~1.82e-12`) caused by minor differences in floating-point operation order rather than strategy logic.

### Summary Metrics Table
![Summary Metrics Table](assets/metrics_parity.png)

---

## Engine Design Comparison

Both engines follow the same execution rules so parity tests remain exact: weights computed at day `t`'s close generate trades executed at day `t+1`'s open, and equity is marked at day `t+1`'s close. Order execution uses `budget = cash - commission * num_buys`, applies flooring only when buys are scaled down, checks `cost > budget` strictly, and skips buys when `budget <= 0`.

| Area | Python (`backtester.py`) | C++ (`qant._engine`) |
| :--- | :--- | :--- |
| **Inputs** | Pandas DataFrames (`weights`, `market`) aligned automatically | Three flat `day × symbol` `TableView` buffers (`opens`, `closes`, `weights`); shape mismatch throws |
| **Up-front validation** | Config validation only | Rejects negative weights, daily weight sums `> 1 + WEIGHT_TOLERANCE`, and `weight > 0` on missing closes |
| **Runtime error handling** | Carries `NaN` through; allows slightly negative cash | `Portfolio::value` throws on held `NaN` close; `applyTrade` throws if cash `< -CASH_TOLERANCE` |
| **NaN weight rows** | Skips rebalance and holds current positions | Treats all-`NaN` rows as "no new target" and holds current positions |
| **Outputs** | Date-indexed DataFrames / Series | Flat buffers (reshaped in binding) + `skippedBuyDays` |
| **Memory** | Allocates new objects each day | Reuses one `BacktestResult` and its buffers across runs |

---

## Issue Caught During Parity Testing

An initial parity check showed a divergence of `344.69` max equity diff and **10,773 C++ trades vs. 110 Python trades** starting on `2020-10-19`:

* **Root cause:** `engine.py` called `.ffill().fillna(0.0)` when reindexing the 93 sparse signal rows onto all 1,748 trading days, turning every non-signal day into an active daily rebalance target in C++.
* **Fix:** Removed `.ffill()` in `src/qant/engine.py` so non-signal days remain `NaN`, matching the sparse rebalance schedule of the Python engine.
* **Result:** C++ trades dropped from `10,773` to `110`, and max equity diff dropped from `344.69` to `5.46e-12`.

