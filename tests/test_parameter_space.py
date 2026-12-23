"""Tests for MovingAverageCrossover.parameter_space().

The parameter space is the contract between a strategy and the sweep: the sweep
builds strategies from these names, ranges and kinds, so a typo or an
out-of-range bound would only show up later as a failed sweep.
"""

from dataclasses import fields, replace

import pytest

from qant.parameter import FloatParameter, IntParameter
from qant.strategies.moving_average_crossover import MovingAverageCrossover


@pytest.fixture(scope="module")
def space() -> list:
    return MovingAverageCrossover.parameter_space()


def _by_name(space: list) -> dict:
    return {p.name: p for p in space}


# ---------------------------------------------------------------------------
# The space matches the strategy's fields
# ---------------------------------------------------------------------------


def test_callable_on_the_class_without_an_instance() -> None:
    # A classmethod: the sweep asks the strategy type, not one configured strategy.
    assert len(MovingAverageCrossover.parameter_space()) > 0


def test_names_match_the_dataclass_fields_exactly(space: list) -> None:
    field_names = {f.name for f in fields(MovingAverageCrossover)}
    space_names = [p.name for p in space]

    assert len(space_names) == len(set(space_names)), "a parameter is listed twice"
    assert set(space_names) == field_names


def test_each_parameter_kind_matches_its_field_type(space: list) -> None:
    defaults = MovingAverageCrossover()
    for p in space:
        default_value = getattr(defaults, p.name)
        if isinstance(default_value, int):
            assert isinstance(p, IntParameter), f"{p.name} is an int field"
        else:
            assert isinstance(p, FloatParameter), f"{p.name} is a float field"


# ---------------------------------------------------------------------------
# Bounds agree with the strategy's validation
# ---------------------------------------------------------------------------


def test_every_default_lies_inside_its_bounds(space: list) -> None:
    defaults = MovingAverageCrossover()
    for p in space:
        value = getattr(defaults, p.name)
        assert p.lower_bound <= value <= p.upper_bound, (
            f"{p.name} default {value} is outside {p.lower_bound}–{p.upper_bound}"
        )


def _other_settings_for(name: str, space: list) -> dict:
    """Settings that keep the windows valid while one window sits at a bound."""
    by_name = _by_name(space)
    if name == "long_window":
        return {"short_window": by_name["short_window"].lower_bound}
    if name == "short_window":
        return {"long_window": by_name["long_window"].upper_bound}
    return {}


@pytest.mark.parametrize("which", ["lower_bound", "upper_bound"])
def test_strategy_accepts_every_bound(space: list, which: str) -> None:
    # A single value from the space must never be invalid on its own; only
    # combinations (short >= long) may be filtered out by the sweep.
    defaults = MovingAverageCrossover()
    for p in space:
        bound = getattr(p, which)
        try:
            replace(defaults, **{p.name: bound}, **_other_settings_for(p.name, space))
        except (TypeError, ValueError) as error:
            pytest.fail(f"{p.name} at its {which} ({bound}) is rejected: {error}")


def test_invalid_window_combination_is_still_rejected() -> None:
    # Both values are inside their own ranges, but the pair is invalid.
    with pytest.raises(ValueError):
        replace(MovingAverageCrossover(), short_window=80, long_window=40)


# ---------------------------------------------------------------------------
# The space can't be changed from outside
# ---------------------------------------------------------------------------


def test_each_call_returns_a_fresh_list() -> None:
    first = MovingAverageCrossover.parameter_space()
    first.clear()
    assert len(MovingAverageCrossover.parameter_space()) == len(
        fields(MovingAverageCrossover)
    )


def test_parameters_are_frozen(space: list) -> None:
    with pytest.raises(AttributeError):
        space[0].lower_bound = 0  # frozen dataclass: narrowing makes a copy instead


def test_narrowed_copy_leaves_the_original_unchanged(space: list) -> None:
    short = _by_name(space)["short_window"]
    narrowed = replace(short, lower_bound=20, upper_bound=80)

    assert (narrowed.lower_bound, narrowed.upper_bound) == (20, 80)
    assert (short.lower_bound, short.upper_bound) == (5, 100)
