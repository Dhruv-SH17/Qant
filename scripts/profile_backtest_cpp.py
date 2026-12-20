from qant.config import load_config
from qant.data import get_bars
from qant.market_data import MarketData
from qant import engine 
from qant.backtester import BacktestConfig
from qant.strategies.moving_average_crossover import MovingAverageCrossover
from dataclasses import dataclass
import pandas as pd
import qant._engine as _engine
import numpy as np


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


def main():
    cfg = load_config()
    backtest_cfg = cfg['backtest']

    universe_symbols = cfg['universe']


    universe_bars = get_bars(universe_symbols, pd.Timestamp("2019-12-30"), pd.Timestamp("2026-10-30"), False, False)
    data = MarketData.from_bars(universe_bars)


    ma_crossover_strategy = MovingAverageCrossover(50, 200)

    ma_weights = ma_crossover_strategy.weights(data)

    backtest_config = BacktestConfig(
        initial_cash=float(backtest_cfg['initial_cash']),
        slippage=float(backtest_cfg['costs']['slippage']),
        commission=float(backtest_cfg['costs']['commission']),
        cash_buffer=float(backtest_cfg['cash_buffer']),
    )

    profile_backtest(data.open, data.close, ma_weights, backtest_config, 10)


if __name__ == "__main__":
    main()