from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parents[2]  # src/trading_bot/paths.py -> project root
CACHE_DIR = PROJECT_ROOT/'data'

CONFIG_PATH = PROJECT_ROOT/'config.yaml'

LOG_DIR = PROJECT_ROOT/'logs'

TRADE_LOG_DIR = PROJECT_ROOT/'trade-logs'