from dataclasses import dataclass
from inspect import Parameter
from math import isfinite

type Parameter = IntParameter | FloatParameter


def _validate_range(upper, lower, step):
    if lower >= upper:
        raise ValueError(
            f"lower_bound ({lower}) must be less than upper_bound ({upper})"
        )

    if step <= 0:
        raise ValueError("finest_step must be greater than 0")

    if step > upper - lower:
        raise ValueError("finest_step must be lower than upper - lower")


@dataclass(frozen=True)
class IntParameter:
    name: str
    lower_bound: int
    upper_bound: int
    finest_step: int  # the finest step worth testing

    def __post_init__(self):

        if (
            type(self.upper_bound) is not int
            or type(self.lower_bound) is not int
            or type(self.finest_step) is not int
        ):
            raise TypeError("IntParameter class can only hold integer values")

        _validate_range(self.upper_bound, self.lower_bound, self.finest_step)


@dataclass(frozen=True)
class FloatParameter:
    name: str
    lower_bound: float
    upper_bound: float
    finest_step: float  # the finest step worth testing

    def __post_init__(self):

        if (
            type(self.upper_bound) not in (int, float)
            or type(self.lower_bound) not in (int, float)
            or type(self.finest_step) not in (int, float)
        ):
            raise TypeError(
                "FloatParameter class can only accept floating point numbers."
            )

        if not all(
            isfinite(x) for x in (self.lower_bound, self.upper_bound, self.finest_step)
        ):
            raise ValueError(
                "Bounds and Step must be finite numbers. (No NaNs or Infinity)"
            )

        object.__setattr__(self, "upper_bound", float(self.upper_bound))
        object.__setattr__(self, "lower_bound", float(self.lower_bound))
        object.__setattr__(self, "finest_step", float(self.finest_step))

        _validate_range(self.upper_bound, self.lower_bound, self.finest_step)
