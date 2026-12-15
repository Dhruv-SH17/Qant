from qant.backtester import run_backtest
from qant.backtest_config import BacktestConfig

from qant.engine import run_backtest
from qant.engine import summarize_metrics as summarize_metrics_cpp
from qant.metrics import summarize_metrics as summarize_metrics_py


from qant.market_data import MarketData
from qant.backtester import run_backtest
from qant.backtest_config import BacktestConfig
from qant.strategies.moving_average_crossover import MovingAverageCrossover
import pandas as pd
import numpy as np

config = BacktestConfig(
    initial_cash=10_000,
    slippage=0.0,
    commission=0.0,
    cash_buffer=0.0
)


def _random_walk_equity(n_days: int = 500, seed: int = 42) -> pd.Series:
    """Seeded random-walk equity curve: realistic ups and downs, identical on every run."""
    rng = np.random.default_rng(seed)
    
    daily_returns = rng.normal(loc=0.0004, scale=0.01, size=n_days - 1)
    
    values = 10_000 * np.cumprod(np.concatenate(([1.0], 1 + daily_returns)))
    dates = pd.bdate_range("2022-01-03", periods=n_days)
    return pd.Series(values, index=dates, name="equity")

RISK_FREE_RATE = 0.0
PERIODS_PER_YEAR = 252

def test_metrics_parity():

    res = _random_walk_equity()

    metrics_cpp = summarize_metrics_cpp(res, RISK_FREE_RATE, PERIODS_PER_YEAR)
    metrics_py = summarize_metrics_py(res, RISK_FREE_RATE, PERIODS_PER_YEAR)

    np.testing.assert_allclose(metrics_cpp["total_return"], metrics_py["total_return"], rtol=1e-12)
    np.testing.assert_allclose(metrics_cpp["cagr"], metrics_py["cagr"], rtol=1e-12)
    np.testing.assert_allclose(metrics_cpp["max_drawdown"], metrics_py["max_drawdown"], rtol=1e-12)
    np.testing.assert_allclose(metrics_cpp["annualized_volatility"], metrics_py["annualized_volatility"], rtol=1e-12)
    np.testing.assert_allclose(metrics_cpp["sharpe"], metrics_py["sharpe"], rtol=1e-12)
    np.testing.assert_allclose(metrics_cpp["sortino"], metrics_py["sortino"], rtol=1e-12)




