// Tests for MetricsAccumulator and computeMetrics.
//
// Expected values for the ratio tests come from the Python metrics module
// (pandas, summarize_metrics rules), so these double as small parity checks.

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

#include "qant/metrics.h"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {
    // $10,000 -> $10,200 (+2%) -> $9,996 (-2%) -> $10,296 (about +3%)
    const std::vector<double> handCurve{10'000.0, 10'200.0, 9'996.0, 10'296.0};

    constexpr double NaN = std::numeric_limits<double>::quiet_NaN();
    constexpr double INF = std::numeric_limits<double>::infinity();
}

// ---------------------------------------------------------------------------
// Values against the Python reference
// ---------------------------------------------------------------------------

TEST_CASE("Hand curve: all six metrics match Python", "[metrics]") {
    const auto m = qant::computeMetrics(handCurve, 2.0);

    CHECK_THAT(m.totalReturn,      WithinRel(0.0296, 1e-12));               // 10,296 / 10,000 - 1
    CHECK_THAT(m.cagr,             WithinRel(0.014692071517265815, 1e-12)); // 1.0296^(1/2) - 1
    CHECK_THAT(m.maxDrawdown,      WithinRel(-0.02, 1e-12));                // 9,996 / 10,200 - 1
    CHECK_THAT(m.annualVolatility, WithinRel(0.4200720370452711, 1e-12));
    CHECK_THAT(m.sharpe,           WithinRel(6.0013716244808215, 1e-12));
    CHECK_THAT(m.sortino,          WithinRel(13.753228376218004, 1e-12));
}

TEST_CASE("Risk-free rate lowers Sharpe and Sortino, leaves the rest", "[metrics]") {
    const auto m = qant::computeMetrics(handCurve, 2.0, 0.04);   // 4% a year

    CHECK_THAT(m.totalReturn,      WithinRel(0.0296, 1e-12));
    CHECK_THAT(m.annualVolatility, WithinRel(0.4200720370452711, 1e-12));
    CHECK_THAT(m.sharpe,           WithinRel(5.906149861372393, 1e-12));
    CHECK_THAT(m.sortino,          WithinRel(13.428435600265617, 1e-12));
}

TEST_CASE("Negative risk-free rate is accepted", "[metrics]") {
    const auto m = qant::computeMetrics(handCurve, 2.0, -0.01);
    // Excess returns are higher than with rf = 0, so Sharpe is higher.
    CHECK(m.sharpe > 6.0013716244808215);
}

// ---------------------------------------------------------------------------
// Drawdown
// ---------------------------------------------------------------------------

TEST_CASE("Day 1 counts as the first peak", "[metrics][drawdown]") {
    // $10,000 -> $9,000 is a 10% drawdown even though day 1 is the only peak.
    const std::vector<double> e{10'000.0, 9'000.0, 9'500.0};
    const auto m = qant::computeMetrics(e, 1.0);
    CHECK_THAT(m.maxDrawdown, WithinRel(-0.10, 1e-12));
}

TEST_CASE("Max drawdown keeps the worst dip, not the last one", "[metrics][drawdown]") {
    // Peak 12,000 -> 9,000 (-25%), recovers to 11,000 (-8.3%).
    const std::vector<double> e{10'000.0, 12'000.0, 9'000.0, 11'000.0};
    const auto m = qant::computeMetrics(e, 1.0);
    CHECK_THAT(m.maxDrawdown, WithinRel(-0.25, 1e-12));
}

TEST_CASE("Curve that only rises has zero drawdown", "[metrics][drawdown]") {
    const std::vector<double> e{10'000.0, 10'100.0, 10'300.0, 10'400.0};
    const auto m = qant::computeMetrics(e, 1.0);
    CHECK(m.maxDrawdown == 0.0);
}

// ---------------------------------------------------------------------------
// NaN rules for Sharpe and Sortino
// ---------------------------------------------------------------------------

TEST_CASE("Flat equity: Sharpe and Sortino are NaN, volatility is 0", "[metrics][nan]") {
    const std::vector<double> e{10'000.0, 10'000.0, 10'000.0, 10'000.0};
    const auto m = qant::computeMetrics(e, 1.0);

    CHECK(std::isnan(m.sharpe));
    CHECK(std::isnan(m.sortino));
    CHECK_THAT(m.annualVolatility, WithinAbs(0.0, 1e-15));
    CHECK(m.totalReturn == 0.0);
    CHECK(m.maxDrawdown == 0.0);
}

TEST_CASE("No losing days: Sortino is NaN but Sharpe is a number", "[metrics][nan]") {
    const std::vector<double> e{10'000.0, 10'100.0, 10'300.0, 10'400.0};
    const auto m = qant::computeMetrics(e, 1.0);

    CHECK(std::isnan(m.sortino));
    CHECK_THAT(m.sharpe,           WithinRel(36.3911839763247, 1e-12));
    CHECK_THAT(m.annualVolatility, WithinRel(0.09120066880416404, 1e-12));
}

// ---------------------------------------------------------------------------
// Streaming use (the batch path)
// ---------------------------------------------------------------------------

TEST_CASE("Feeding values one by one equals computeMetrics", "[metrics][accumulator]") {
    qant::MetricsAccumulator acc(0.04, 252);
    acc.reset(handCurve.front());
    for (std::size_t i = 1; i < handCurve.size(); ++i) {
        acc.add(handCurve[i]);
    }
    const auto streamed = acc.finish(2.0);
    const auto stored = qant::computeMetrics(handCurve, 2.0, 0.04, 252);

    CHECK(streamed.totalReturn == stored.totalReturn);
    CHECK(streamed.cagr == stored.cagr);
    CHECK(streamed.maxDrawdown == stored.maxDrawdown);
    CHECK(streamed.annualVolatility == stored.annualVolatility);
    CHECK(streamed.sharpe == stored.sharpe);
    CHECK(streamed.sortino == stored.sortino);
}

TEST_CASE("reset clears everything: reusing an accumulator gives identical results", "[metrics][accumulator]") {
    qant::MetricsAccumulator acc;

    // First run: a different curve with a deep drawdown.
    acc.reset(10'000.0);
    acc.add(5'000.0);
    acc.add(7'000.0);
    (void)acc.finish(1.0);

    // Second run on the hand curve must not remember the first.
    acc.reset(handCurve[0]);
    for (std::size_t i = 1; i < handCurve.size(); ++i) {
        acc.add(handCurve[i]);
    }
    const auto reused = acc.finish(2.0);
    const auto fresh = qant::computeMetrics(handCurve, 2.0);

    CHECK(reused.maxDrawdown == fresh.maxDrawdown);
    CHECK(reused.annualVolatility == fresh.annualVolatility);
    CHECK(reused.sharpe == fresh.sharpe);
    CHECK(reused.sortino == fresh.sortino);
}

TEST_CASE("finish does not change the accumulator", "[metrics][accumulator]") {
    qant::MetricsAccumulator acc;
    acc.reset(handCurve[0]);
    for (std::size_t i = 1; i < handCurve.size(); ++i) {
        acc.add(handCurve[i]);
    }
    const auto first = acc.finish(2.0);
    const auto second = acc.finish(2.0);
    CHECK(first.sharpe == second.sharpe);
    CHECK(first.totalReturn == second.totalReturn);
}

// ---------------------------------------------------------------------------
// Validation
// ---------------------------------------------------------------------------

TEST_CASE("Constructor rejects bad settings", "[metrics][validation]") {
    CHECK_THROWS_AS(qant::MetricsAccumulator(NaN, 252), std::invalid_argument);
    CHECK_THROWS_AS(qant::MetricsAccumulator(INF, 252), std::invalid_argument);
    CHECK_THROWS_AS(qant::MetricsAccumulator(0.0, 0), std::invalid_argument);
    CHECK_THROWS_AS(qant::MetricsAccumulator(0.0, -1), std::invalid_argument);
    CHECK_NOTHROW(qant::MetricsAccumulator(0.0, 1));
}

TEST_CASE("reset rejects a first equity that is not a positive number", "[metrics][validation]") {
    qant::MetricsAccumulator acc;
    CHECK_THROWS_AS(acc.reset(0.0), std::invalid_argument);
    CHECK_THROWS_AS(acc.reset(-100.0), std::invalid_argument);
    CHECK_THROWS_AS(acc.reset(NaN), std::invalid_argument);
    CHECK_THROWS_AS(acc.reset(INF), std::invalid_argument);
    CHECK_NOTHROW(acc.reset(0.05));   // tiny but positive is fine
}

TEST_CASE("finish needs at least 2 returns", "[metrics][validation]") {
    qant::MetricsAccumulator acc;
    acc.reset(10'000.0);
    CHECK_THROWS_AS(acc.finish(1.0), std::invalid_argument);   // 0 returns

    acc.add(10'100.0);
    CHECK_THROWS_AS(acc.finish(1.0), std::invalid_argument);   // 1 return

    acc.add(10'200.0);
    CHECK_NOTHROW(acc.finish(1.0));                            // 2 returns
}

TEST_CASE("finish rejects years <= 0", "[metrics][validation]") {
    CHECK_THROWS_AS(qant::computeMetrics(handCurve, 0.0), std::invalid_argument);
    CHECK_THROWS_AS(qant::computeMetrics(handCurve, -1.0), std::invalid_argument);
    CHECK_NOTHROW(qant::computeMetrics(handCurve, 0.5));   // half a year is valid
}

TEST_CASE("computeMetrics rejects an empty curve", "[metrics][validation]") {
    const std::vector<double> empty;
    CHECK_THROWS_AS(qant::computeMetrics(empty, 1.0), std::invalid_argument);
}