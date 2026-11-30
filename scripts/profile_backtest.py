from qant.config import load_config
from qant.data import get_bars
from qant.market_data import MarketData
from qant.backtester import run_backtest
from qant.strategies.moving_average_crossover import MovingAverageCrossover
from qant.backtester import CostModel
from time import perf_counter

cfg = load_config()
backtest_cfg = cfg['backtest']

universe_symbols = cfg['universe']
benchmark_symbol = cfg['benchmark']

universe_bars = get_bars(universe_symbols, cfg['data']['start'], cfg['data']['end'], False, False)
data = MarketData.from_bars(universe_bars)


ma_crossover_strategy = MovingAverageCrossover(50, 200)

ma_weights = ma_crossover_strategy.weights(data)

perf_counter()
result_ma_50 = run_backtest(
    ma_weights,
    data,
    float(backtest_cfg['initial_cash']),
    CostModel(cfg['backtest']['costs']['slippage'], 0.0),
    float(cfg['backtest']['cash_buffer'])
)
perf_counter()