"""Parity test: the Numba holdings loop must give exactly the same holdings as the
original pure-Python loop it replaced.

The reference below is a copy of the old `_holdings_for_symbol` logic, kept here
as a frozen specification. Prices are synthetic and seeded, so the test runs
anywhere (CI included) and is identical on every run.
"""

from dataclasses import replace

import numpy as np
import pandas as pd
import pytest

from qant.market_data import MarketData
from qant.strategies.moving_average_crossover import MovingAverageCrossover


# ---------------------------------------------------------------------------
# Reference: the original pure-Python loop, unchanged except that the strategy's
# settings are passed in, and it also counts stop-loss exits.
# ---------------------------------------------------------------------------

def _reference_holdings_for_symbol(
    opens: pd.Series,
    closes: pd.Series,
    buy_signal: pd.Series,
    sell_signal: pd.Series,
    strategy: MovingAverageCrossover,
) -> tuple[pd.Series, int]:
    held = []
    stop_exits = 0
    cooldown = 0
    stop_loss_count = 0
    entry_price = None
    holding = False
    bought_at_next_open = False

    open_arr = opens.to_numpy()
    close_arr = closes.to_numpy()
    buy_signal_arr = buy_signal.to_numpy()
    sell_signal_arr = sell_signal.to_numpy()

    for i in range(len(close_arr)):
        open_today = open_arr[i]
        close_today = close_arr[i]

        if bought_at_next_open:
            entry_price = open_today
            bought_at_next_open = False
            stop_loss_count = 0

        if holding:
            if entry_price is not None:
                if close_today < (entry_price * (1 - strategy.stop_distance)):
                    stop_loss_count += 1
                else:
                    stop_loss_count = 0
            if stop_loss_count >= strategy.stop_days:
                holding = False
                cooldown = strategy.cooldown_days - 1
                entry_price = None
                stop_loss_count = 0
                stop_exits += 1
            elif sell_signal_arr[i]:
                holding = False
                entry_price = None
                stop_loss_count = 0
        else:
            if cooldown > 0:
                cooldown -= 1
            elif buy_signal_arr[i]:
                holding = True
                bought_at_next_open = True

        held.append(holding)

    return pd.Series(held, index=closes.index), stop_exits


def _reference_holdings(
    data: MarketData,
    signals: tuple[pd.DataFrame, pd.DataFrame],
    strategy: MovingAverageCrossover,
) -> tuple[pd.DataFrame, int]:
    buy_confirmed, sell_confirmed = signals
    holdings = {}
    total_stop_exits = 0
    for symbol in data.close.columns:
        series, stops = _reference_holdings_for_symbol(
            data.open[symbol],
            data.close[symbol],
            buy_confirmed[symbol],
            sell_confirmed[symbol],
            strategy,
        )
        holdings[symbol] = series
        total_stop_exits += stops
    return pd.DataFrame(holdings, columns=data.close.columns), total_stop_exits


# ---------------------------------------------------------------------------
# Synthetic market data
# ---------------------------------------------------------------------------

def _synthetic_market(n_days: int = 800, seed: int = 7) -> MarketData:
    """Seeded random-walk prices for 4 symbols.

    Daily moves of about 2% make trends, reversals and stop-losses all happen.
    Symbol "LATE" has no data for its first 150 days, like an ETF that launched
    after the others (XLRE, XLC), so NaN prices are covered too.
    """
    rng = np.random.default_rng(seed)
    symbols = ["AAA", "BBB", "CCC", "LATE"]
    dates = pd.bdate_range("2020-01-01", periods=n_days)

    daily_returns = rng.normal(loc=0.0003, scale=0.02, size=(n_days, len(symbols)))
    closes = 100 * np.cumprod(1 + daily_returns, axis=0)

    # Open = yesterday's close plus a small overnight gap.
    gaps = rng.normal(loc=0.0, scale=0.005, size=(n_days, len(symbols)))
    opens = np.empty_like(closes)
    opens[0] = closes[0]
    opens[1:] = closes[:-1] * (1 + gaps[1:])

    closes_df = pd.DataFrame(closes, index=dates, columns=symbols)
    opens_df = pd.DataFrame(opens, index=dates, columns=symbols)
    closes_df.iloc[:150, closes_df.columns.get_loc("LATE")] = np.nan
    opens_df.iloc[:150, opens_df.columns.get_loc("LATE")] = np.nan

    # Only open and close are used by this strategy; close stands in for the rest.
    return MarketData(opens_df, closes_df, closes_df, closes_df, closes_df)


# ---------------------------------------------------------------------------
# Parameter sets: the defaults plus settings that make every branch fire often
# ---------------------------------------------------------------------------

PARAMETER_SETS = {
    "defaults": {},
    "fast_tight_stop": {
        "short_window": 5, "long_window": 20, "stop_distance": 0.01, "stop_days": 1,
    },
    "fast_no_cooldown": {
        "short_window": 5, "long_window": 20, "stop_distance": 0.01, "stop_days": 1,
        "cooldown_days": 0,
    },
    "medium_wide_stop": {
        "short_window": 10, "long_window": 40, "stop_distance": 0.05, "cooldown_days": 5,
    },
    "instant_signals": {
        "short_window": 8, "long_window": 30, "confirm_days": 1, "stop_days": 2,
        "buy_margin": 0.0, "sell_margin": 0.0,
    },
}

# Sets with short windows and tight stops must actually trigger stop-losses,
# otherwise this test would not be checking the stop-loss and cooldown logic.
SETS_THAT_MUST_STOP = {"fast_tight_stop", "fast_no_cooldown", "instant_signals"}


@pytest.fixture(scope="module")
def market() -> MarketData:
    return _synthetic_market()


@pytest.mark.parametrize("set_name", list(PARAMETER_SETS))
def test_numba_holdings_match_reference(market: MarketData, set_name: str) -> None:
    strategy = replace(MovingAverageCrossover(), **PARAMETER_SETS[set_name])
    signals = strategy._signals(market)

    expected, stop_exits = _reference_holdings(market, signals, strategy)
    actual = strategy._holdings(market, signals)

    # The data must exercise the logic, or a match proves nothing.
    assert expected.to_numpy().any(), f"{set_name}: no position was ever held"
    if set_name in SETS_THAT_MUST_STOP:
        assert stop_exits > 0, f"{set_name}: no stop-loss fired in the synthetic data"

    pd.testing.assert_frame_equal(actual, expected)


@pytest.mark.parametrize("set_name", list(PARAMETER_SETS))
def test_late_listed_symbol_is_never_held_before_its_data_starts(
    market: MarketData, set_name: str
) -> None:
    strategy = replace(MovingAverageCrossover(), **PARAMETER_SETS[set_name])
    holdings = strategy._holdings(market, strategy._signals(market))
    assert not holdings["LATE"].iloc[:150].any()


def test_numba_holdings_are_the_same_on_a_second_call(market: MarketData) -> None:
    # The first call compiles; the second runs the compiled (or cached) version.
    strategy = replace(MovingAverageCrossover(), **PARAMETER_SETS["fast_tight_stop"])
    signals = strategy._signals(market)
    first = strategy._holdings(market, signals)
    second = strategy._holdings(market, signals)
    pd.testing.assert_frame_equal(first, second)