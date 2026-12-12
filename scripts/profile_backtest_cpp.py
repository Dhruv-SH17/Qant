from qant.config import load_config
from qant.data import get_bars
from qant.market_data import MarketData
from qant import engine 
from qant.backtester import BacktestConfig
from qant.strategies.moving_average_crossover import MovingAverageCrossover

def main():
    cfg = load_config()
    backtest_cfg = cfg['backtest']

    universe_symbols = cfg['universe']


    universe_bars = get_bars(universe_symbols, cfg['data']['start'], cfg['data']['end'], False, False)
    data = MarketData.from_bars(universe_bars)


    ma_crossover_strategy = MovingAverageCrossover(50, 200)

    ma_weights = ma_crossover_strategy.weights(data)

    backtest_config = BacktestConfig(
        initial_cash=float(backtest_cfg['initial_cash']),
        slippage=float(backtest_cfg['costs']['slippage']),
        commission=float(backtest_cfg['costs']['commission']),
        cash_buffer=float(backtest_cfg['cash_buffer']),
    )

    engine.profile_backtest(data.open, data.close, ma_weights, backtest_config, 10)


if __name__ == "__main__":
    main()