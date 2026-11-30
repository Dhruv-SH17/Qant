import pandas as pd
from pandas import Timestamp
from qant.paths import TRADE_LOG_DIR
from pathlib import Path
from qant.strategies.base import Strategy
folder = Path(TRADE_LOG_DIR)
folder.mkdir(parents=True, exist_ok=True)

def save_log(trades: pd.DataFrame, run_time: Timestamp, strategy: str) -> None:

    trades.to_csv(folder/f"{strategy}-{run_time.strftime("%Y-%m-%d_%H-%M-%S")}.csv", index=False)
    