from dataclasses import dataclass

@dataclass(frozen=True)
class BacktestConfig:

    initial_cash: float
    slippage: float
    commission: float
    whole_share_sizing: bool = False
    cash_buffer: float = 0.02

    def __post_init__(self) -> None:
        if self.slippage < 0 or self.commission < 0:
            raise ValueError(f"Costs must be non-negative. got {self}")
        
        if not (self.initial_cash > 0):
            raise ValueError(f"Initial cash must be positive, got {self.initial_cash}")

        if not (0 <= self.cash_buffer < 1):
                raise ValueError(f"Cash buffer must be between [0, 1). Got: {self.cash_buffer}")