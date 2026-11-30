from qant.config import load_config
from qant.data import get_bars
from qant.market_data import MarketData
from qant.backtester import run_backtest
from qant.strategies.moving_average_crossover import MovingAverageCrossover
from qant.backtester import CostModel
from time import perf_counter
from statistics import median, mean


def main():
    cfg = load_config()
    backtest_cfg = cfg['backtest']

    universe_symbols = cfg['universe']


    universe_bars = get_bars(universe_symbols, cfg['data']['start'], cfg['data']['end'], False, False)
    data = MarketData.from_bars(universe_bars)


    ma_crossover_strategy = MovingAverageCrossover(50, 200)

    ma_weights = ma_crossover_strategy.weights(data)

    # only for warming up
    run_backtest(
        ma_weights,
        data,
        float(backtest_cfg['initial_cash']),
        CostModel(backtest_cfg['costs']['slippage'], 0.0),
        float(cfg['backtest']['cash_buffer'])
    )

    times: list[float] = []

    for i in range (10):

        start = perf_counter()
        run_backtest(
            weights=ma_weights,
            market=data,
            initial_cash=float(backtest_cfg['initial_cash']),
            costs=CostModel(backtest_cfg['costs']['slippage'], backtest_cfg['costs']['commission']),
            cash_buffer=float(backtest_cfg['cash_buffer'])
        )
        elapsed = perf_counter() - start
        times.append(elapsed)
        # print(f"backtest{i+1}: {elapsed:.3f} s")

    print(f"Min: {min(times):.3f}s | Max: {max(times):.3f}s | Median: {median(times):.3f}s | Average: {mean(times):.3f}s")
    print(f"Days Measured: {data.close.index.size}")
    print(f"Number of Symbols: {data.close.columns.size}")


if __name__ == "__main__":
    main()