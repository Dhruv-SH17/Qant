"""Tests for IntParameter and FloatParameter."""

import math

import pytest

from qant.parameter import FloatParameter, IntParameter


# ---------------------------------------------------------------------------
# IntParameter
# ---------------------------------------------------------------------------


def test_int_parameter_valid() -> None:
    p = IntParameter("short_window", 5, 100, 1)
    assert (p.lower_bound, p.upper_bound, p.finest_step) == (5, 100, 1)


@pytest.mark.parametrize(
    "lower, upper, step",
    [
        (5.0, 100, 1),  # float bound
        (5, 100.5, 1),  # float bound
        (5, 100, 1.0),  # float step
        (True, 100, 1),  # bool is not accepted as an int
        ("5", 100, 1),  # string
    ],
)
def test_int_parameter_rejects_non_ints(lower, upper, step) -> None:
    with pytest.raises(TypeError):
        IntParameter("x", lower, upper, step)


@pytest.mark.parametrize(
    "lower, upper, step",
    [
        (100, 5, 1),  # lower above upper
        (50, 50, 1),  # empty range
        (5, 100, 0),  # zero step
        (5, 100, -1),  # negative step
        (5, 10, 6),  # step wider than the range
    ],
)
def test_int_parameter_rejects_bad_ranges(lower, upper, step) -> None:
    with pytest.raises(ValueError):
        IntParameter("x", lower, upper, step)


def test_int_parameter_step_equal_to_range_is_allowed() -> None:
    p = IntParameter("x", 5, 10, 5)
    assert p.finest_step == 5


# ---------------------------------------------------------------------------
# FloatParameter
# ---------------------------------------------------------------------------


def test_float_parameter_valid() -> None:
    p = FloatParameter("stop_distance", 0.01, 0.2, 0.001)
    assert (p.lower_bound, p.upper_bound, p.finest_step) == (0.01, 0.2, 0.001)


def test_float_parameter_converts_whole_numbers_to_float() -> None:
    p = FloatParameter("drop", -5, 0, 1)
    assert type(p.lower_bound) is float
    assert type(p.upper_bound) is float
    assert type(p.finest_step) is float


@pytest.mark.parametrize(
    "lower, upper, step",
    [
        ("0", 1.0, 0.1),  # string
        (True, 1.0, 0.1),  # bool
        (0.0, None, 0.1),  # None
    ],
)
def test_float_parameter_rejects_non_numbers(lower, upper, step) -> None:
    with pytest.raises(TypeError):
        FloatParameter("x", lower, upper, step)


@pytest.mark.parametrize(
    "lower, upper, step",
    [
        (math.nan, 1.0, 0.1),
        (0.0, math.inf, 0.1),
        (-math.inf, 1.0, 0.1),
        (0.0, 1.0, math.nan),
    ],
)
def test_float_parameter_rejects_nan_and_infinity(lower, upper, step) -> None:
    with pytest.raises(ValueError):
        FloatParameter("x", lower, upper, step)


@pytest.mark.parametrize(
    "lower, upper, step",
    [
        (1.0, 0.0, 0.1),  # lower above upper
        (0.5, 0.5, 0.1),  # empty range
        (0.0, 1.0, 0.0),  # zero step
        (0.0, 1.0, -0.1),  # negative step
        (0.0, 0.1, 0.2),  # step wider than the range
    ],
)
def test_float_parameter_rejects_bad_ranges(lower, upper, step) -> None:
    with pytest.raises(ValueError):
        FloatParameter("x", lower, upper, step)
