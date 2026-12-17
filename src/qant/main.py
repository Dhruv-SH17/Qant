from qant.config import load_config
from qant.market_data import symbol_bars, field_table
from qant.data import get_bars, data_report
import pandas as pd
import logging
from qant.backtester import run_backtest
from qant.backtest_config import BacktestConfig
from qant.strategies.buy_and_hold import BuyAndHold
from qant.strategies.moving_average_crossover import MovingAverageCrossover
from qant.market_data import MarketData
import matplotlib.pyplot as plt
from matplotlib.axes import Axes
from qant.reporting import save_log
from qant.plots import plot_dashboard, add_tooltips
from mplcursors import cursor
from qant.metrics import round_trip_analysis

from qant import engine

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
ma_crossover_strategy_50 = MovingAverageCrossover(50, 200)




ma_weights_50 = ma_crossover_strategy_50.weights(data)
buy_hold_weights = buyhold_strategy.weights(data)


backtest_config = BacktestConfig(
    initial_cash=float(cfg['backtest']['initial_cash']),
    slippage=float(cfg['backtest']['costs']['slippage']),
    commission=float(cfg['backtest']['costs']['commission']),
    whole_share_sizing=False,
    cash_buffer=float(cfg['backtest']['cash_buffer'])
)

result_ma_50 = run_backtest(
    ma_weights_50,
    data,
    config=backtest_config
)

result_ma_cpp = engine.run_backtest(data.open,
    data.close,
    ma_weights_50,
    backtest_config
)

result_buy_hold = run_backtest(
    buy_hold_weights,
    data,
    config=backtest_config
)

now = pd.Timestamp.now()
save_log(result_buy_hold.trades, now, buyhold_strategy.name)



equity_dict = {f"ma_crossover_strategy_CPP": result_ma_cpp.equity,
                f"{ma_crossover_strategy_50.name}": result_ma_50.equity}


dashboard = plot_dashboard(equity_dict, f"{ma_crossover_strategy_50.name}", start_date=pd.Timestamp(ma_weights_50.index[0]))
#pd.Timestamp("2021-01-01")
cursor = add_tooltips(dashboard)
plt.show()
