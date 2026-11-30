from dataclasses import dataclass, asdict, fields
from qant.backtester import Trade
from datetime import date
import pandas as pd
from pandas import Timestamp
from typing import Any


@dataclass(frozen=True)
class RoundTrip:
    """One completed trade: from a buy out of a flat position until the position is flat again."""

    symbol: str
    entry_date: pd.Timestamp
    exit_date: pd.Timestamp
    cost: float      # all buys, including commissions
    proceeds: float  # all sells, after commissions

    @property
    def profit_and_loss(self) -> float:
        return self.proceeds - self.cost

    @property
    def trip_return(self) -> float:
        """Return on the money put in, as a fraction (0.05 = +5%)."""
        return self.proceeds / self.cost - 1

    @property
    def holding_days(self) -> int:
        """Calendar days from entry to exit."""
        return (self.exit_date - self.entry_date).days

    def to_row(self) -> dict[str, Any]:
        """Fields plus derived values, for one row of the round-trip table."""
        return asdict(self) | {
            "profit_and_loss": self.profit_and_loss,
            "trip_return": self.trip_return,
            "holding_days": self.holding_days,
        }


ROUND_TRIP_COLUMNS = [
    "symbol",
    "entry_date",
    "exit_date",
    "cost",
    "proceeds",
    "profit_and_loss",
    "trip_return",
    "holding_days",
]