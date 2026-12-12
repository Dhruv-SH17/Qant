from matplotlib.figure import Figure
import matplotlib.pyplot as plt
from matplotlib.axes import Axes
from matplotlib.ticker import PercentFormatter
from matplotlib.dates import num2date
import pandas as pd
from typing import Any
from qant.metrics import calculate_drawdown_series, calculate_rolling_volatility, summarize_metrics
import mplcursors



# Benchmark plot constants
BENCHMARK_STYLE: dict[str, Any] = {"color": "orange", "linestyle": ":", "zorder": 3}
# Metric format constants
METRIC_FORMATS = {
    "total_return": "{:.1%}",
    "cagr": "{:.1%}",
    "max_drawdown": "{:.1%}",
    "annualized_volatility": "{:.1%}",
    "sharpe": "{:.2f}",
    "sortino": "{:.2f}",
}
# Short version of metrics labels
METRIC_LABELS = {
    "total_return": "Return",
    "cagr": "CAGR",
    "max_drawdown": "Max DD",
    "annualized_volatility": "Vol",
    "sharpe": "Sharpe",
    "sortino": "Sortino",
}

def _show_point(sel):
    date = num2date(sel.target[0]).strftime("%Y-%m-%d")
    value = sel.target[1]
    box = sel.annotation.get_bbox_patch()
    box.set_alpha(0.5)
    box.set_facecolor("white")
    box.set_edgecolor(sel.artist.get_color())
    if sel.artist.axes.get_title() == "Equity":
        sel.annotation.set_text(f"{sel.artist.get_label()}\n{date}\n${value:,.2f}")
    else:
        sel.annotation.set_text(f"{sel.artist.get_label()}\n{date}\n${value:,.1%}")

def add_tooltips(fig: Figure) -> mplcursors.Cursor:
    """Show the label, date and value of the point under the mouse
    on every line in the figure. Keep the returned cursor alive
    until the figure is closed."""
    lines = []
    for chart in fig.axes:
        lines.extend(chart.get_lines())

    cursor = mplcursors.cursor(lines, hover=False)
    cursor.connect("add", _show_point)
    return cursor


def _prepare_curves(curves: dict[str, pd.Series],
                    start_date: pd.Timestamp | None = None,
                    starting_value: float = 10000) -> dict[str, pd.Series]:

    if not curves:
        raise ValueError("Curves dictionary cannot be empty.")

    prepared = dict(curves)

    for strategy, equity in curves.items():
        if equity.empty:
            raise ValueError(f"Data is missing for {strategy}")
        if start_date is not None:
            sliced_curve = equity.loc[start_date:]
            if sliced_curve.empty:
                raise ValueError(f"No data for {strategy} after {start_date}")
            prepared[strategy] = sliced_curve
            
        first_value = prepared[strategy].iloc[0]
        if pd.isna(first_value) or first_value <= 0:
            raise ValueError(f"The first date data must be positive. Got: {first_value}")
        rebased = prepared[strategy] / first_value * starting_value
        prepared[strategy] = rebased

    return prepared

def _draw_table(summary_data: pd.DataFrame, table_axes: Axes) -> Axes:

    cell_text = []
    transposed = summary_data.T
    for _, row in transposed.iterrows():
        cell_text.append([
        "–" if pd.isna(value) else METRIC_FORMATS[str(metric)].format(value)
        for metric, value in row.items()
    ])

    table = table_axes.table(
        cellText=cell_text,
        rowLabels=list(transposed.index),
        colLabels=[METRIC_LABELS[str(metric)] for metric in transposed.columns],
        loc="upper center"
    )
    
    table.auto_set_font_size(False)
    table.set_fontsize(9)
    table.scale(1, 1.5)
        
    return table_axes

def _plot_volatility_curves(equity: dict[str, pd.Series],
                            volatility_axes: Axes,
                            volatility_window: int = 63,
                            periods_per_year: int = 252,
                            benchmark: str | None = None) -> Axes:
    """Plots each strategy's volatility onto the volatility_axes"""

    for strategy, curve in equity.items():
        style = BENCHMARK_STYLE if strategy == benchmark else {}
        rolling_volatility = calculate_rolling_volatility(curve, volatility_window, periods_per_year)
        volatility_axes.plot(rolling_volatility, label=strategy, **style)

    volatility_axes.yaxis.set_major_formatter(PercentFormatter(xmax=1))

    volatility_axes.set_ylabel("Volatility")
    return volatility_axes

def _plot_drawdown_curves(equity: dict[str, pd.Series],
                   drawdown_axes: Axes,
                   benchmark: str | None = None) -> Axes:
    """Plots each strategy's drawdown onto the drawdown_axes"""

    for strategy, curve in equity.items():
        style = BENCHMARK_STYLE if strategy == benchmark else {}
        drawdown_axes.plot(calculate_drawdown_series(curve), label=strategy, **style)
    
    drawdown_axes.yaxis.set_major_formatter(PercentFormatter(xmax=1))
    
    drawdown_axes.set_ylabel("Drawdown")
    return drawdown_axes

def _plot_equity_curves(equity: dict[str, pd.Series],
                        equity_axes: Axes,
                        benchmark: str | None = None) -> Axes:
    """Plots each strategy's equity onto the equity_axes"""
    
    for strategy, curve in equity.items():
        style = BENCHMARK_STYLE if strategy == benchmark else {}
        equity_axes.plot(curve, label=strategy, **style)

    equity_axes.legend(**{"frameon": False, "fontsize": "small"})
    equity_axes.set_ylabel("Portfolio Value ($)")
    return equity_axes

def plot_dashboard(
    curves: dict[str, pd.Series],
    benchmark: str | None = None,
    start_date: pd.Timestamp | None = None,
    volatility_window: int = 63,
    risk_free_rate: float = 0.0,
    periods_per_year: int = 252,
    title: str | None = None,
) -> Figure:
    """Draw equity, rolling volatility and drawdown for multiple curves,
    with a table of their metrics.

    Curves are sliced to start_date (if given) and rebased to the same
    starting value, so they are compared over the same period.
    Returns the figure; the caller shows or saves it.
    """
    if len(curves) > 6:
        raise ValueError(f"The dashboard doesn't accept more than 6 strategies. Got: {len(curves)}")
    
    if benchmark is not None and benchmark not in curves:
        raise ValueError(f"Benchmark '{benchmark}' is not one of the curves")

    prepared = _prepare_curves(curves, start_date)

    metrics_summary = {}

    # preparing the table
    for strategy, curve in prepared.items():
        metrics_summary[strategy] = summarize_metrics(curve, risk_free_rate, periods_per_year)

    metrics_table = pd.concat(metrics_summary, axis=1)


    # preparing the plot
    fig, axes = plt.subplot_mosaic(
        [["equity", "table"],
         ["volatility", "table"],
         ["drawdown", "table"]],
        figsize=(14, 9),
        width_ratios=[3, 1],
        height_ratios=[2, 1, 1],
    )

    axes["volatility"].sharex(axes["equity"])
    axes["drawdown"].sharex(axes["equity"])

    axes["equity"].set_title("Equity")
    axes["volatility"].set_title(f"Rolling volatility ({volatility_window} days)")
    axes["drawdown"].set_title("Drawdown")
    axes["table"].axis("off")

    _plot_equity_curves(prepared, axes["equity"], benchmark)
    _plot_drawdown_curves(prepared, axes["drawdown"], benchmark)
    _plot_volatility_curves(prepared, axes["volatility"],
                            volatility_window=volatility_window,
                            periods_per_year=periods_per_year,
                            benchmark= benchmark)
    _draw_table(metrics_table, axes["table"])

    # only keep the labels that are touching the edge of the window
    for name in ("equity", "volatility", "drawdown"):
        axes[name].label_outer()

    all_charts = []

    # for axis in fig.axes:
    #     all_charts += axis.get_lines()

    

    if title is not None:
        fig.suptitle(title)
    fig.tight_layout()

    return fig

