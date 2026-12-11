#include "qant/backtester.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <limits>
#include <stdexcept>
#include <vector>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// Fractional shares, no costs; each test sets only what it needs.
qant::BacktestConfig makeConfig(double initialCash, double cashBuffer, bool wholeShares = false) {
    return qant::BacktestConfig{
        .initialCash = initialCash,
        .cashBuffer = cashBuffer,
        .wholeShareSizing = wholeShares,
    };
}

}  // namespace

// ---------------------------------------------------------------------------
// Basic sizing
// ---------------------------------------------------------------------------

TEST_CASE("targetShares: equal weights, sized after the cash buffer", "[backtester][targetShares]") {
    const auto config = makeConfig(10'000.0, 0.02);
    const qant::Portfolio portfolio(config.initialCash, 2);

    const std::vector<double> weights{0.5, 0.5};
    const std::vector<double> closes{100.0, 50.0};
    std::vector<double> out(2);

    qant::targetShares(portfolio, weights, closes, config, out);

    // investable = $10,000 x 0.98 = $9,800
    // symbol 0: 0.5 x $9,800 / $100 = 49
    // symbol 1: 0.5 x $9,800 / $50  = 98
    REQUIRE_THAT(out[0], WithinRel(49.0, 1e-12));
    REQUIRE_THAT(out[1], WithinRel(98.0, 1e-12));
}

TEST_CASE("targetShares: sizes from total value, not just cash", "[backtester][targetShares]") {
    const auto config = makeConfig(10'000.0, 0.02);
    qant::Portfolio portfolio(config.initialCash, 1);
    portfolio.applyTrade(qant::Trade{0, 0, 10.0, 100.0, 0.0});  // cash $9,000, 10 shares

    const std::vector<double> weights{1.0};
    const std::vector<double> closes{120.0};
    std::vector<double> out(1);

    qant::targetShares(portfolio, weights, closes, config, out);

    // value = $9,000 + 10 x $120 = $10,200; investable = $10,200 x 0.98 = $9,996
    // target = $9,996 / $120 = 83.3
    REQUIRE_THAT(out[0], WithinRel(83.3, 1e-12));
}

TEST_CASE("targetShares: overwrites the buffer instead of adding to it", "[backtester][targetShares]") {
    const auto config = makeConfig(10'000.0, 0.02);
    const qant::Portfolio portfolio(config.initialCash, 2);

    const std::vector<double> weights{0.5, 0.5};
    const std::vector<double> closes{100.0, 50.0};
    std::vector<double> out{999.0, 999.0};  // leftovers from an earlier day

    qant::targetShares(portfolio, weights, closes, config, out);

    REQUIRE_THAT(out[0], WithinRel(49.0, 1e-12));
    REQUIRE_THAT(out[1], WithinRel(98.0, 1e-12));
}

// ---------------------------------------------------------------------------
// Hold and sell
// ---------------------------------------------------------------------------

TEST_CASE("targetShares: a NaN weight keeps the current position", "[backtester][targetShares]") {
    const auto config = makeConfig(10'000.0, 0.02);
    qant::Portfolio portfolio(config.initialCash, 2);
    portfolio.applyTrade(qant::Trade{0, 0, 10.0, 100.0, 0.0});  // hold 10 of symbol 0

    const std::vector<double> weights{kNaN, 0.5};
    const std::vector<double> closes{100.0, 50.0};
    std::vector<double> out(2);

    qant::targetShares(portfolio, weights, closes, config, out);

    // symbol 0: NaN weight = hold, so 10
    // symbol 1: value $9,000 + $1,000 = $10,000 -> $9,800 x 0.5 / $50 = 98
    REQUIRE_THAT(out[0], WithinRel(10.0, 1e-12));
    REQUIRE_THAT(out[1], WithinRel(98.0, 1e-12));
}

TEST_CASE("targetShares: a zero weight sells everything", "[backtester][targetShares]") {
    const auto config = makeConfig(10'000.0, 0.02);
    qant::Portfolio portfolio(config.initialCash, 1);
    portfolio.applyTrade(qant::Trade{0, 0, 10.0, 100.0, 0.0});

    const std::vector<double> weights{0.0};
    const std::vector<double> closes{100.0};
    std::vector<double> out(1);

    qant::targetShares(portfolio, weights, closes, config, out);

    REQUIRE_THAT(out[0], WithinAbs(0.0, 1e-12));
}

TEST_CASE("targetShares: an unheld symbol with no price stays at zero", "[backtester][targetShares]") {
    const auto config = makeConfig(10'000.0, 0.02);
    const qant::Portfolio portfolio(config.initialCash, 2);

    // Symbol 1 isn't listed yet (NaN close) and the strategy holds it (NaN weight).
    const std::vector<double> weights{1.0, kNaN};
    const std::vector<double> closes{100.0, kNaN};
    std::vector<double> out(2);

    qant::targetShares(portfolio, weights, closes, config, out);

    REQUIRE_THAT(out[0], WithinRel(98.0, 1e-12));  // $9,800 / $100
    REQUIRE_THAT(out[1], WithinAbs(0.0, 1e-12));   // keeps its current 0 shares
}

TEST_CASE("targetShares: a held symbol with no price throws", "[backtester][targetShares]") {
    const auto config = makeConfig(10'000.0, 0.02);
    qant::Portfolio portfolio(config.initialCash, 1);
    portfolio.applyTrade(qant::Trade{0, 0, 10.0, 100.0, 0.0});

    const std::vector<double> weights{0.0};
    const std::vector<double> closes{kNaN};
    std::vector<double> out(1);

    // The portfolio can't be valued, so sizing can't happen (Portfolio::value throws).
    REQUIRE_THROWS_AS(qant::targetShares(portfolio, weights, closes, config, out),
                      std::invalid_argument);
}

// ---------------------------------------------------------------------------
// Whole-share sizing
// ---------------------------------------------------------------------------

TEST_CASE("targetShares: fractional shares when whole-share sizing is off", "[backtester][targetShares]") {
    const auto config = makeConfig(1'000.0, 0.0);
    const qant::Portfolio portfolio(config.initialCash, 1);

    const std::vector<double> weights{1.0};
    const std::vector<double> closes{300.0};
    std::vector<double> out(1);

    qant::targetShares(portfolio, weights, closes, config, out);

    REQUIRE_THAT(out[0], WithinRel(1'000.0 / 300.0, 1e-12));  // 3.333...
}

TEST_CASE("targetShares: whole-share sizing rounds down", "[backtester][targetShares]") {
    const auto config = makeConfig(1'000.0, 0.0, true);
    const qant::Portfolio portfolio(config.initialCash, 1);

    const std::vector<double> weights{1.0};
    const std::vector<double> closes{300.0};
    std::vector<double> out(1);

    qant::targetShares(portfolio, weights, closes, config, out);

    REQUIRE(out[0] == 3.0);  // $1,000 / $300 = 3.33 -> 3
}

TEST_CASE("targetShares: whole-share sizing ignores floating-point fuzz", "[backtester][targetShares]") {
    const auto config = makeConfig(700.0, 0.0, true);
    const qant::Portfolio portfolio(config.initialCash, 1);

    // 0.7 x $700 / $10 is exactly 49, but in floating point it comes out as 48.99999999999999.
    // Without rounding to 9 decimals first, floor would give 48.
    const std::vector<double> weights{0.7};
    const std::vector<double> closes{10.0};
    std::vector<double> out(1);

    REQUIRE(0.7 * 700.0 / 10.0 < 49.0);  // confirms the test data really has the fuzz

    qant::targetShares(portfolio, weights, closes, config, out);

    REQUIRE(out[0] == 49.0);
}

