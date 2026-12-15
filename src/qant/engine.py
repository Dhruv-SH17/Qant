import numpy as np
import pandas as pd
from qant import _engine
from dataclasses import dataclass
from qant.utils import validate_index_is_date

from qant.backtest_config import BacktestConfig
from qant.backtester import BacktestResult as BacktestResultPy



def run_backtest(opens, closes, weights, config):
    if config is None:
        raise ValueError("No config passed to the C++ engine")

    cpp_config = _engine.BacktestConfig(
        initial_cash=config.initial_cash,
        cash_buffer=config.cash_buffer,
        slippage=config.slippage,
        commission=config.commission,
        whole_share_sizing=config.whole_share_sizing
    )

    weights_aligned = weights.reindex(opens.index, columns=opens.columns)
    

    opens_arr = np.ascontiguousarray(opens, dtype=np.float64)
    closes_arr = np.ascontiguousarray(closes, dtype=np.float64)
    weights_arr = np.ascontiguousarray(weights_aligned, dtype=np.float64)


    n_symbols = opens_arr.shape[1]
    bt = _engine.Backtester(config=cpp_config, n_symbols=n_symbols)
    res = bt.run(opens=opens_arr, closes=closes_arr, weights=weights_arr)

    index = opens.index
    symbols = opens.columns

    t = res["trades"]
    trades = pd.DataFrame({
        "date": index[t["date"]],            # day indices → dates
        "symbol": symbols[t["symbol"]],    # symbol indices → tickers
        "shares": t["shares"],
        "price": t["prices"],
        "commission": t["commissions"],
    })

    result_py = BacktestResultPy(
        equity=pd.Series(res["equity"], index=index, name="equity"),
        cash=pd.Series(res["cash"], index=index, name="cash"),
        positions=pd.DataFrame(res["positions"], index=index, columns=symbols),
        trades=trades,
    )

    return result_py

def summarize_metrics(equity: pd.Series, risk_free_rate: float = 0.0, periods_per_year: int = 252):

    validate_index_is_date(equity)

    last_date = equity.index[-1].date()
    first_date = equity.index[0].date() 

    total_days_timedelta = last_date-first_date
    years = total_days_timedelta.days / 365.25

    equity_arr = np.ascontiguousarray(equity.to_numpy(dtype=np.float64))
    res = _engine.compute_metrics(equity_arr, years, risk_free_rate, periods_per_year) 

    return pd.Series(res)


@dataclass(frozen=True)
class ProfileResult:
    min_ms: float
    max_ms: float
    median_ms: float
    avg_ms: float
    times_ms: list[float]


def profile_backtest(
    opens: pd.DataFrame,
    closes: pd.DataFrame,
    weights: pd.DataFrame,
    config: BacktestConfig | None = None,
    runs: int = 10,
) -> ProfileResult:
    if config is None:
        config = BacktestConfig(
            initial_cash=10000,
            slippage=0.0005,
            commission=0.0,
        )

    cpp_config = _engine.BacktestConfig(
        initial_cash=config.initial_cash,
        cash_buffer=config.cash_buffer,
        slippage=config.slippage,
        commission=config.commission,
        whole_share_sizing=config.whole_share_sizing,
    )

    weights_aligned = weights.reindex(opens.index, columns=opens.columns)

    opens_arr = np.ascontiguousarray(opens, dtype=np.float64)
    closes_arr = np.ascontiguousarray(closes, dtype=np.float64)
    weights_arr = np.ascontiguousarray(weights_aligned, dtype=np.float64)

    res = _engine.profile_backtest(
        config=cpp_config,
        n_symbols=opens_arr.shape[1],
        opens=opens_arr,
        closes=closes_arr,
        weights=weights_arr,
        runs=runs,
    )

    print(f"Min: {res.min_ms:.3f}ms | Max: {res.max_ms:.3f}ms | Median: {res.median_ms:.3f}ms | Average: {res.avg_ms:.3f}ms")
    print(f"Days Measured: {closes.index.size}")
    print(f"Number of Symbols: {closes.columns.size}")

    return ProfileResult(
        min_ms=res.min_ms,
        max_ms=res.max_ms,
        median_ms=res.median_ms,
        avg_ms=res.avg_ms,
        times_ms=list(res.times_ms),
    )