import pandas as pd
import pytest

from qant.metrics import round_trip_analysis, ROUND_TRIP_COLUMNS, RoundTrip


def make_trades(rows: list[tuple[str, str, float, float, float]]) -> pd.DataFrame:
    """Build a trades log in the backtester's format from (date, symbol, shares, price, commission) rows."""
    trades = pd.DataFrame(rows, columns=["date", "symbol", "shares", "price", "commission"])
    trades["date"] = pd.to_datetime(trades["date"])
    return trades



def test_top_ups_partial_exits_and_open_position():
    # Rows deliberately out of date order and with symbols mixed together.
    trades = make_trades([
        ("2024-01-02", "XLK", 10, 100.0, 1.0),
        ("2024-01-09", "XLK", 5, 110.0, 1.0),    # top-up: same trip
        ("2024-02-01", "XLK", -15, 120.0, 1.0),  # full exit
        ("2024-01-03", "XLF", 20, 50.0, 1.0),
        ("2024-01-20", "XLF", -8, 45.0, 1.0),    # partial exit: same trip
        ("2024-02-05", "XLF", -12, 40.0, 1.0),   # final exit
        ("2024-03-01", "XLK", 3, 130.0, 1.0),    # still open: left out
    ])

    result = round_trip_analysis(trades).sort_values("symbol").reset_index(drop=True)

    expected = pd.DataFrame(
        [
            {
                "symbol": "XLF",
                "entry_date": pd.Timestamp("2024-01-03"),
                "exit_date": pd.Timestamp("2024-02-05"),
                "cost": 1_001.0,      # 20 x $50 + $1
                "proceeds": 838.0,
                "profit_and_loss": -163.0,
                "trip_return": 838.0 / 1_001.0 - 1,
                "holding_days": 33,   # Jan 3 -> Feb 5    # ($360 - $1) + ($480 - $1)
            },
            {
                "symbol": "XLK",
                "entry_date": pd.Timestamp("2024-01-02"),
                "exit_date": pd.Timestamp("2024-02-01"),
                "cost": 1_552.0,      # ($1,000 + $1) + ($550 + $1)
                "proceeds": 1_799.0,  # $1,800 - $1
                "profit_and_loss": 247.0,
                "trip_return": 1_799.0 / 1_552.0 - 1,
                "holding_days": 30,   # Jan 2 -> Feb 1
            },
        ],
        columns=ROUND_TRIP_COLUMNS,
    )

    pd.testing.assert_frame_equal(result, expected)

def test_same_symbol_gives_separate_trips_with_reset_state():
    trades = make_trades([
        ("2024-01-02", "XLE", 10, 50.0, 0.0),
        ("2024-01-10", "XLE", -10, 55.0, 0.0),
        ("2024-02-01", "XLE", 4, 60.0, 0.0),
        ("2024-02-15", "XLE", -4, 57.0, 0.0),
    ])

    result = round_trip_analysis(trades)

    assert len(result) == 2
    assert list(result["cost"]) == pytest.approx([500.0, 240.0])  # second trip does not include the first's $500
    assert list(result["proceeds"]) == pytest.approx([550.0, 228.0])
    assert list(result["entry_date"]) == [pd.Timestamp("2024-01-02"), pd.Timestamp("2024-02-01")]


def test_float_leftover_still_closes_the_trip():
    trades = make_trades([
        ("2024-01-02", "XLU", 0.1, 100.0, 0.0),
        ("2024-01-03", "XLU", 0.2, 100.0, 0.0),
        ("2024-01-04", "XLU", -0.3, 100.0, 0.0),  # 0.1 + 0.2 - 0.3 is not exactly 0.0 in floats
    ])

    result = round_trip_analysis(trades)

    assert len(result) == 1


def test_empty_log_returns_empty_table_with_columns():
    trades = make_trades([])

    result = round_trip_analysis(trades)

    assert result.empty
    assert list(result.columns) == ROUND_TRIP_COLUMNS


def test_buy_only_log_has_no_trips():
    trades = make_trades([
        ("2019-12-31", "XLB", 40.84, 26.67, 0.0),
        ("2019-12-31", "XLE", 47.93, 22.61, 0.0),
    ])

    result = round_trip_analysis(trades)

    assert result.empty
    assert list(result.columns) == ROUND_TRIP_COLUMNS


def test_sell_while_flat_raises():
    trades = make_trades([("2024-01-02", "XLF", -5, 40.0, 0.0)])

    with pytest.raises(ValueError, match="no shares are held"):
        round_trip_analysis(trades)


def test_selling_more_than_held_raises():
    trades = make_trades([
        ("2024-01-02", "XLF", 5, 40.0, 0.0),
        ("2024-01-03", "XLF", -8, 41.0, 0.0),
    ])

    with pytest.raises(ValueError, match="went negative"):
        round_trip_analysis(trades)
