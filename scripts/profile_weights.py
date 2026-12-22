from qant.config import load_config
from qant.data import get_bars
from qant.market_data import MarketData
from qant.backtester import run_backtest, BacktestConfig
from qant.strategies.moving_average_crossover import MovingAverageCrossover
from pandas import Timestamp
import cProfile, pstats

def main():
    cfg = load_config()
    backtest_cfg = cfg['backtest']

    universe_symbols = cfg['universe']


    universe_bars = get_bars(universe_symbols, Timestamp("2019-12-30"), cfg['data']['end'], False, False)
    data = MarketData.from_bars(universe_bars)


    ma_crossover_strategy = MovingAverageCrossover(50, 200)
    #warm up numba
    ma_crossover_strategy.weights(data)     
    profiler = cProfile.Profile()
    profiler.enable()
    for _ in range(20):
        ma_crossover_strategy.weights(data)
    profiler.disable()
    pstats.Stats(profiler).sort_stats("cumulative").print_stats(20)
    
    

if __name__ == "__main__":
    main()