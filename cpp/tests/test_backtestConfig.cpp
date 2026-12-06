#include "qant/backtestConfig.h"

#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <stdexcept>

namespace {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// A valid starting point: each test changes one field.
qant::BacktestConfig validConfig() {
    return qant::BacktestConfig{
        .initialCash = 10'000.0,
        .cashBuffer = 0.02,
        .slippage = 0.0005,
        .commission = 1.0,
        .wholeShareSizing = false,
    };
}

}  // namespace

TEST_CASE("a valid config passes validation", "[config]") {
    const qant::BacktestConfig config = validConfig();

    REQUIRE_NOTHROW(config.validate());
}

TEST_CASE("defaults match the Python backtester", "[config]") {
    const qant::BacktestConfig config{.initialCash = 10'000.0};

    REQUIRE(config.cashBuffer == 0.02);
    REQUIRE(config.slippage == 0.0);
    REQUIRE(config.commission == 0.0);
    REQUIRE_FALSE(config.wholeShareSizing);
    REQUIRE_NOTHROW(config.validate());
}

TEST_CASE("initial cash must be positive", "[config]") {
    qant::BacktestConfig config = validConfig();

    config.initialCash = 0.0;
    REQUIRE_THROWS_AS(config.validate(), std::invalid_argument);

    config.initialCash = -100.0;
    REQUIRE_THROWS_AS(config.validate(), std::invalid_argument);

    config.initialCash = kNaN;
    REQUIRE_THROWS_AS(config.validate(), std::invalid_argument);
}

TEST_CASE("cash buffer must be in [0, 1)", "[config]") {
    qant::BacktestConfig config = validConfig();

    SECTION("0 is allowed (lower limit included)") {
        config.cashBuffer = 0.0;
        REQUIRE_NOTHROW(config.validate());
    }

    SECTION("just below 1 is allowed") {
        config.cashBuffer = 0.99;
        REQUIRE_NOTHROW(config.validate());
    }

    SECTION("exactly 1 is rejected (upper limit excluded)") {
        config.cashBuffer = 1.0;
        REQUIRE_THROWS_AS(config.validate(), std::invalid_argument);
    }

    SECTION("negative is rejected") {
        config.cashBuffer = -0.01;
        REQUIRE_THROWS_AS(config.validate(), std::invalid_argument);
    }

    SECTION("NaN is rejected") {
        config.cashBuffer = kNaN;
        REQUIRE_THROWS_AS(config.validate(), std::invalid_argument);
    }

    SECTION("infinity is rejected by the upper limit") {
        config.cashBuffer = std::numeric_limits<double>::infinity();
        REQUIRE_THROWS_AS(config.validate(), std::invalid_argument);
    }
}

TEST_CASE("slippage must be non-negative", "[config]") {
    qant::BacktestConfig config = validConfig();

    SECTION("zero slippage is allowed") {
        config.slippage = 0.0;
        REQUIRE_NOTHROW(config.validate());
    }

    SECTION("negative slippage is rejected") {
        config.slippage = -0.0001;
        REQUIRE_THROWS_AS(config.validate(), std::invalid_argument);
    }

    SECTION("NaN slippage is rejected") {
        config.slippage = kNaN;
        REQUIRE_THROWS_AS(config.validate(), std::invalid_argument);
    }
}

TEST_CASE("commission must be non-negative", "[config]") {
    qant::BacktestConfig config = validConfig();

    SECTION("zero commission is allowed") {
        config.commission = 0.0;
        REQUIRE_NOTHROW(config.validate());
    }

    SECTION("negative commission is rejected") {
        config.commission = -1.0;
        REQUIRE_THROWS_AS(config.validate(), std::invalid_argument);
    }

    SECTION("NaN commission is rejected") {
        config.commission = kNaN;
        REQUIRE_THROWS_AS(config.validate(), std::invalid_argument);
    }
}