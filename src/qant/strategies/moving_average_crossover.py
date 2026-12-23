from dataclasses import dataclass
from inspect import Parameter

import numpy as np
import pandas as pd

from qant.backtester import _validate_weights
from qant.features import calculate_sma
from qant.market_data import MarketData
from numba import njit
from qant.parameter import FloatParameter, IntParameter


@njit(cache=True)
def _holdings_numba(opens, closes, buy, sell, stop_distance, stop_days, cooldown_days):
    """Compiled holdings loop for all symbols.

    opens, closes: float64 arrays (days x symbols); buy, sell: bool arrays (days x symbols).
    Returns a bool array (days x symbols): True where the symbol is held at that day's close.
    """
    n_days, n_symbols = closes.shape
    held = np.zeros((n_days, n_symbols), dtype=np.bool_)

    for s in range(n_symbols):
        cooldown = 0
        stop_loss_count = 0
        entry_price = np.nan  # NaN = no position
        holding = False
        bought_at_next_open = False

        for i in range(n_days):
            # In the morning fill yesterday's decision
            if bought_at_next_open:
                entry_price = opens[i, s]
                bought_at_next_open = False
                stop_loss_count = 0

            if holding:
                if not np.isnan(entry_price):
                    if closes[i, s] < entry_price * (1 - stop_distance):
                        stop_loss_count += 1
                    else:
                        stop_loss_count = 0
                if stop_loss_count >= stop_days:
                    holding = False
                    # The day the stop-loss is executed counts as day 1 of the cooldown.
                    cooldown = cooldown_days - 1
                    entry_price = np.nan
                    stop_loss_count = 0
                elif sell[i, s]:
                    holding = False
                    entry_price = np.nan
                    stop_loss_count = 0
            else:
                if cooldown > 0:
                    cooldown -= 1
                elif buy[i, s]:
                    holding = True
                    bought_at_next_open = True

            held[i, s] = holding

    return held


@dataclass(frozen=True)
class MovingAverageCrossover:
    """Moving-average crossover strategy with a stop-loss and re-entry cooldown.

    Buy signal: If the 50 day SMA (simple moving average) is at least 1% higher
    than the 200 day SMA for 3 consecutive days.

    How much to buy: Instead of using risk-based sizing, the weight will just divided equally at
    1/N (N=number of stocks in the universe)

    Sell signal: If the 50 day SMA price is at least 2% lower than the 200 day SMA price for 3 days consecutively.

    Stop-loss: If the close of the stock falls more than 2.5% below entry price (open price on the day position was entered)
    for 3 days consecutively. (checked at each close, and filled at next open)
    The first day is counted at t+1's close (because the entry price )

    Re-entry cooldown: If there is a stop-loss, but then immediately another buy signal 3 days later, no trades will happen.
    There is a cooldown of 12 trading days before re-entry into a stock.

    Warm-up: No trades for the first 200 days + 3 days for signal checks.

    The middle zone: If the 50 day SMA is neither 1% above or 2% below the 200 day SMA, nothing happens.

    Timing: follows the standard model in strategies/base.py. Decisions are made
    at each day's close and filled at the next day's open.
    """

    @property
    def name(self) -> str:
        """Identifies the strategy and its settings, e.g. 'ma_crossover_50_200'."""
        return f"ma_crossover_{self.short_window}_{self.long_window}"

    short_window: int = 50  # how long is the short SMA window (in days)
    long_window: int = 200  # how long is the long SMA window (in days)
    buy_margin: float = (
        0.01  # how far above the long sma must the short sma be for a buy signal
    )
    sell_margin: float = (
        0.02  # how far below the long sma must the short sma be for a sell signal
    )
    confirm_days: int = 3  # how many consecutive days trigger a signal (buy or sell)
    cooldown_days: int = 12
    stop_days: int = 3  # how many consecutive days trigger a stop-loss signal
    stop_distance: float = 0.025  # what percentage below entry triggers stop-loss

    def weights(self, data: MarketData) -> pd.DataFrame:
        """Returns a weights table where buys are replaced with 1/N and sells are replaced with 0. NaN means nothing happens"""
        holding_table = self._holdings(data, self._signals(data))
        yesterday_holdings = holding_table.shift(1, fill_value=False)
        bought_mask = holding_table & ~yesterday_holdings
        sold_mask = yesterday_holdings & ~holding_table
        num_of_symbols = len(data.close.columns)

        table = pd.DataFrame(
            np.nan, index=holding_table.index, columns=holding_table.columns
        )
        bought_table = table.mask(bought_mask, 1 / num_of_symbols)
        sold_table = bought_table.mask(sold_mask, 0)
        target_weights = sold_table.dropna(how="all")

        _validate_weights(
            target_weights, data.close.columns, pd.DatetimeIndex(data.close.index)
        )
        return target_weights

    def _signals(self, data: MarketData) -> tuple[pd.DataFrame, pd.DataFrame]:
        """Returns a tuple with a two dataframes for all symboles.
        The first one is where buys are confirmed.
        The second one is where sells are confirmed."""
        close = data.close
        close_sma_short = calculate_sma(close, self.short_window)
        close_sma_long = calculate_sma(close, self.long_window)

        buy_condition = close_sma_short >= (close_sma_long * (1 + self.buy_margin))
        sell_condition = close_sma_short <= (close_sma_long * (1 - self.sell_margin))

        buy_confirmed = (
            buy_condition.rolling(self.confirm_days).sum() == self.confirm_days
        )
        sell_confirmed = (
            sell_condition.rolling(self.confirm_days).sum() == self.confirm_days
        )

        return (buy_confirmed, sell_confirmed)

    def _holdings(
        self, data: MarketData, confirmed_tables: tuple[pd.DataFrame, pd.DataFrame]
    ) -> pd.DataFrame:
        """Whether each symbol is held at each day's close (pandas in, compiled loop inside)."""
        buy_confirmed, sell_confirmed = confirmed_tables

        held = _holdings_numba(
            data.open.to_numpy(dtype=np.float64),
            data.close.to_numpy(dtype=np.float64),
            buy_confirmed.to_numpy(dtype=np.bool_),
            sell_confirmed.to_numpy(dtype=np.bool_),
            self.stop_distance,
            self.stop_days,
            self.cooldown_days,
        )
        return pd.DataFrame(held, index=data.close.index, columns=data.close.columns)

    @classmethod
    def parameter_space(cls) -> list[Parameter]:

        return [
            FloatParameter(
                name="sell_margin", lower_bound=0.0, upper_bound=0.05, finest_step=0.001
            ),
            FloatParameter(
                name="buy_margin", lower_bound=0.0, upper_bound=0.05, finest_step=0.001
            ),
            FloatParameter(
                name="stop_distance",
                lower_bound=0.01,
                upper_bound=0.20,
                finest_step=0.001,
            ),
            IntParameter(
                name="short_window", lower_bound=5, upper_bound=100, finest_step=1
            ),
            IntParameter(
                name="long_window", lower_bound=20, upper_bound=300, finest_step=1
            ),
            IntParameter(
                name="confirm_days", lower_bound=1, upper_bound=10, finest_step=1
            ),
            IntParameter(
                name="cooldown_days", lower_bound=0, upper_bound=30, finest_step=1
            ),
            IntParameter(
                name="stop_days", lower_bound=1, upper_bound=10, finest_step=1
            ),
        ]

    def __post_init__(self):

        float_fields = ("sell_margin", "buy_margin", "stop_distance")
        int_fields = (
            "short_window",
            "long_window",
            "confirm_days",
            "cooldown_days",
            "stop_days",
        )

        for field_name in int_fields:
            val = getattr(self, field_name)

            if type(val) is not int:
                raise TypeError(f"{field_name} must be a int. Got: {type(val)}")

        for field_name in float_fields:
            val = getattr(self, field_name)

            if type(val) not in (float, int):
                raise TypeError(f"{field_name} must be a number. Got: {type(val)}")

            if not np.isfinite(val):
                raise ValueError(f"{field_name} must be a finite value. Got: {val}")

            object.__setattr__(self, field_name, float(val))

        for field_name in ("sell_margin", "buy_margin"):
            val = getattr(self, field_name)

            if not val >= 0:
                raise ValueError(
                    f"{field_name} must be greater than or equal to 0. Got: {val}"
                )

        if not self.short_window >= 1:
            raise ValueError("Short window must be greater than or equal to 1.")

        if not self.long_window >= 1:
            raise ValueError("Long window must be greater than or equal to 1.")

        if self.short_window >= self.long_window:
            raise ValueError("Short window can't must be lower than Long window.")

        if self.sell_margin >= 1:
            raise ValueError(f"Sell margin ({self.sell_margin}) must be lower than 1.")

        if not self.confirm_days > 0:
            raise ValueError("Confirm days must be bigger than 0.")

        if not self.stop_days >= 1:
            raise ValueError("Stop days must be greater than or equal to 1.")

        if not self.cooldown_days >= 0:
            raise ValueError("Cooldown days must be greater than or equal to 0.")
