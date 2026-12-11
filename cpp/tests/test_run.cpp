#include "qant/backtester.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <limits>
#include <stdexcept>
#include <vector>

using Catch::Matchers::WithinRel;

namespace {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// The hand case from the Python tests: 4 days x 2 symbols (A, B), row-major.
const std::vector<double> kOpens{100.0, 40.0,  101.0, 44.0,  103.0, 45.0,  99.0, 42.0};
const std::vector<double> kCloses{102.0, 42.0,  102.0, 44.0,  101.0, 43.0,  98.0, 42.0};
// Buy-and-hold: 50/50 on day 0, then hold (NaN) every day after.
const std::vector<double> kWeights{0.5, 0.5,  kNaN, kNaN,  kNaN, kNaN,  kNaN, kNaN};

qant::BacktestResult runBuyAndHold(double cashBuffer) {
    const qant::BacktestConfig config{.initialCash = 10'000.0, .cashBuffer = cashBuffer};
    qant::Backtester backtester(config, 2);
    qant::BacktestResult result;
    backtester.run(qant::TableView(kOpens, 4, 2), qant::TableView(kCloses, 4, 2),
                   qant::TableView(kWeights, 4, 2), result);
    return result;
}

}  // namespace

TEST_CASE("run: buy-and-hold with a 2% cash buffer matches the hand calculation", "[backtester][run]") {
    const auto result = runBuyAndHold(0.02);

    // Day 0 close: investable $9,800 -> A 9,800 x 0.5 / $102, B 9,800 x 0.5 / $42.
    // Day 1 open: buys cost $9,985.29 (under $10,000), cash left $14.71.
    // Day 3 close: A x $98 + B x $42 + $14.71 = $9,622.55.
    REQUIRE(result.equity.size() == 4);
    REQUIRE_THAT(result.equity.back(), WithinRel(9'622.549019607843, 1e-12));
    REQUIRE(result.trades.size() == 2);            // one buy per symbol, on day 1
    REQUIRE(result.trades[0].day_ == 1);
    REQUIRE(result.skippedBuyDays.empty());
}

TEST_CASE("run: buys scale down when overnight prices push cost above cash", "[backtester][run]") {
    const auto result = runBuyAndHold(0.0);

    // Day 0 close: investable $10,000 -> targets cost $10,189.08 at day 1's opens.
    // Buys are scaled by $10,000 / $10,189.08 = 0.981443, leaving cash at ~0.
    // Day 3 close: equity $9,621.99 (same as the Python test).
    REQUIRE_THAT(result.equity.back(), WithinRel(9'621.99, 1e-6));
    REQUIRE(result.cash.back() < 1e-6);
    REQUIRE(result.cash.back() > -1e-6);
}

TEST_CASE("run: running twice on the same backtester gives identical results", "[backtester][run]") {
    const qant::BacktestConfig config{.initialCash = 10'000.0, .cashBuffer = 0.02};
    qant::Backtester backtester(config, 2);
    const qant::TableView opens(kOpens, 4, 2), closes(kCloses, 4, 2), weights(kWeights, 4, 2);

    qant::BacktestResult first;
    qant::BacktestResult second;
    backtester.run(opens, closes, weights, first);
    backtester.run(opens, closes, weights, second);

    // Proves the portfolio and pending state are reset between runs.
    REQUIRE(first.equity == second.equity);
    REQUIRE(first.positions == second.positions);
    REQUIRE(first.trades.size() == second.trades.size());
}

TEST_CASE("run: tables with different shapes are rejected", "[backtester][run]") {
    const qant::BacktestConfig config{.initialCash = 10'000.0};
    qant::Backtester backtester(config, 2);
    qant::BacktestResult result;

    const std::vector<double> threeDays{100.0, 40.0, 101.0, 44.0, 103.0, 45.0};

    REQUIRE_THROWS_AS(backtester.run(qant::TableView(threeDays, 3, 2), qant::TableView(kCloses, 4, 2),
                                     qant::TableView(kWeights, 4, 2), result),
                      std::invalid_argument);
}
