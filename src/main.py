from config import load_config
from market_data import symbol_bars, field_table
from data import get_bars, data_report
import pandas as pd
import logging
from backtester import run_backtest, CostModel
from strategies.buy_and_hold import BuyAndHold
from strategies.moving_average_crossover import MovingAverageCrossover
from market_data import MarketData
import matplotlib.pyplot as plt
from matplotlib.axes import Axes
from reporting import save_log
from plots import plot_dashboard, add_tooltips
from mplcursors import cursor

logging.basicConfig(level=logging.INFO, 
                    format="%(asctime)s %(levelname)s %(message)s",
                    handlers=[
                        logging.StreamHandler(),
                        #logging.FileHandler(LOG_DIR/"bot.log", encoding="utf-8") for future live bot logging
                    ])

cfg = load_config()


#symbols = cfg['universe'] + [cfg['benchmark']]


universe_symbols = cfg['universe']
benchmark_symbol = cfg['benchmark']

universe_bars = get_bars(universe_symbols, cfg['data']['start'], cfg['data']['end'])
data = MarketData.from_bars(universe_bars)


buyhold_strategy = BuyAndHold()
ma_crossover_strategy = MovingAverageCrossover(15, 100)
ma_crossover_strategy_2 = MovingAverageCrossover(50, 200)

ma_weights_15 = ma_crossover_strategy.weights(data)
ma_weights_50 = ma_crossover_strategy_2.weights(data)
buy_hold_weights = buyhold_strategy.weights(data)

backtest_cfg = cfg['backtest']

result_ma_15 = run_backtest(
    ma_weights_15,
    data,
    float(backtest_cfg['initial_cash']),
    CostModel(cfg['backtest']['costs']['slippage'], 0.0),
    float(cfg['backtest']['cash_buffer'])
)

result_ma_50 = run_backtest(
    ma_weights_50,
    data,
    float(backtest_cfg['initial_cash']),
    CostModel(cfg['backtest']['costs']['slippage'], 0.0),
    float(cfg['backtest']['cash_buffer'])
)


result_buy_hold = run_backtest(
    buy_hold_weights,
    data,
    float(backtest_cfg['initial_cash']),
    CostModel(cfg['backtest']['costs']['slippage'], 0.0),
    float(cfg['backtest']['cash_buffer'])
)

now = pd.Timestamp.now()
save_log(result_buy_hold.trades, now, buyhold_strategy.name)

equity_dict = {f"{ma_crossover_strategy.name}": result_ma_15.equity,
               f"{buyhold_strategy.name}": result_buy_hold.equity,
               f"{ma_crossover_strategy_2.name}": result_ma_50.equity}
dashboard = plot_dashboard(equity_dict, buyhold_strategy.name, pd.Timestamp("2021-01-01"))
cursor = add_tooltips(dashboard)
plt.show()