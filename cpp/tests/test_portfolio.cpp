#include "qant/portfolio.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <limits>
#include <stdexcept>
#include <vector>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

} 
TEST_CASE("a new portfolio is all cash with no positions", "[portfolio]") {
    const qant::Portfolio portfolio(10'000.0, 3);

    REQUIRE_THAT(portfolio.cash(), WithinRel(10'000.0, 1e-12));
    REQUIRE(portfolio.shares().size() == 3);
    for (const double shares : portfolio.shares()) {
        REQUIRE(shares == 0.0);
    }
}

TEST_CASE("constructor rejects non-positive cash and zero symbols", "[portfolio]") {
    REQUIRE_THROWS_AS(qant::Portfolio(0.0, 3), std::invalid_argument);
    REQUIRE_THROWS_AS(qant::Portfolio(-100.0, 3), std::invalid_argument);
    REQUIRE_THROWS_AS(qant::Portfolio(10'000.0, 0), std::invalid_argument);
}

// ---------------------------------------------------------------------------
// value
// ---------------------------------------------------------------------------

TEST_CASE("an all-cash portfolio is worth its cash at any prices", "[portfolio][value]") {
    const qant::Portfolio portfolio(10'000.0, 3);

    const std::vector<double> prices{100.0, 200.0, 300.0};
    const std::vector<double> all_missing{kNaN, kNaN, kNaN};

    REQUIRE_THAT(portfolio.value(prices), WithinRel(10'000.0, 1e-12));
    // Nothing is held, so missing prices don't matter.
    REQUIRE_THAT(portfolio.value(all_missing), WithinRel(10'000.0, 1e-12));
}

TEST_CASE("value moves with the price of a held position", "[portfolio][value]") {
    qant::Portfolio portfolio(1'000.0, 1);
    portfolio.applyTrade(qant::Trade{0, 0, 3.0, 300.0, 0.0});  // cash $100

    // $100 + 3 x $310 = $1,030
    const std::vector<double> prices{310.0};
    REQUIRE_THAT(portfolio.value(prices), WithinRel(1'030.0, 1e-12));
}

TEST_CASE("value adds up several positions and the cash", "[portfolio][value]") {
    qant::Portfolio portfolio(10'000.0, 3);
    portfolio.applyTrade(qant::Trade{0, 0, 10.0, 100.0, 0.0});  // -$1,000
    portfolio.applyTrade(qant::Trade{0, 2, 5.0, 200.0, 0.0});   // -$1,000, cash $8,000

    // $8,000 + 10 x $110 + 5 x $210 = $10,150
    const std::vector<double> prices{110.0, 50.0, 210.0};
    REQUIRE_THAT(portfolio.value(prices), WithinRel(10'150.0, 1e-12));
}

TEST_CASE("a missing price for a symbol not held is ignored", "[portfolio][value]") {
    qant::Portfolio portfolio(1'000.0, 2);
    portfolio.applyTrade(qant::Trade{0, 0, 2.0, 100.0, 0.0});  // cash $800

    // $800 + 2 x $120 = $1,040; symbol 1 is not held, so its NaN is fine
    const std::vector<double> prices{120.0, kNaN};
    REQUIRE_THAT(portfolio.value(prices), WithinRel(1'040.0, 1e-12));
}

TEST_CASE("value rejects a price list of the wrong length", "[portfolio][value]") {
    const qant::Portfolio portfolio(10'000.0, 3);

    const std::vector<double> too_few{100.0, 200.0};
    const std::vector<double> too_many{100.0, 200.0, 300.0, 400.0};

    REQUIRE_THROWS_AS(portfolio.value(too_few), std::invalid_argument);
    REQUIRE_THROWS_AS(portfolio.value(too_many), std::invalid_argument);
}

// ---------------------------------------------------------------------------
// applyTrade
// ---------------------------------------------------------------------------

TEST_CASE("selling a whole position leaves exactly zero shares", "[portfolio][trade]") {
    qant::Portfolio portfolio(10'000.0, 1);
    portfolio.applyTrade(qant::Trade{0, 0, 10.0, 50.0, 0.0});
    portfolio.applyTrade(qant::Trade{1, 0, -10.0, 55.0, 0.0});

    REQUIRE(portfolio.shares()[0] == 0.0);
    // $10,000 - $500 + $550 = $10,050
    REQUIRE_THAT(portfolio.cash(), WithinRel(10'050.0, 1e-12));
}

TEST_CASE("a trade only changes its own symbol", "[portfolio][trade]") {
    qant::Portfolio portfolio(10'000.0, 3);
    portfolio.applyTrade(qant::Trade{0, 1, 4.0, 25.0, 0.0});

    const auto shares = portfolio.shares();
    REQUIRE(shares[0] == 0.0);
    REQUIRE(shares[1] == 4.0);
    REQUIRE(shares[2] == 0.0);
}

TEST_CASE("spending exactly all the cash is allowed", "[portfolio][trade]") {
    qant::Portfolio portfolio(1'000.0, 1);

    REQUIRE_NOTHROW(portfolio.applyTrade(qant::Trade{0, 0, 10.0, 100.0, 0.0}));
    REQUIRE_THAT(portfolio.cash(), WithinAbs(0.0, 1e-12));
}

// ---------------------------------------------------------------------------
// reset
// ---------------------------------------------------------------------------

TEST_CASE("reset restores the starting cash and clears positions", "[portfolio][reset]") {
    qant::Portfolio portfolio(10'000.0, 3);
    portfolio.applyTrade(qant::Trade{0, 0, 10.0, 50.0, 1.0});
    portfolio.applyTrade(qant::Trade{0, 2, 3.0, 100.0, 1.0});

    portfolio.reset();

    REQUIRE_THAT(portfolio.cash(), WithinRel(10'000.0, 1e-12));
    REQUIRE(portfolio.shares().size() == 3);
    for (const double shares : portfolio.shares()) {
        REQUIRE(shares == 0.0);
    }
}

TEST_CASE("reset with new cash also becomes the starting cash", "[portfolio][reset]") {
    qant::Portfolio portfolio(10'000.0, 2);

    portfolio.reset(5'000.0);
    REQUIRE_THAT(portfolio.cash(), WithinRel(5'000.0, 1e-12));

    portfolio.applyTrade(qant::Trade{0, 0, 10.0, 100.0, 0.0});
    portfolio.reset();

    REQUIRE_THAT(portfolio.cash(), WithinRel(5'000.0, 1e-12));
    REQUIRE(portfolio.shares()[0] == 0.0);
}

TEST_CASE("reset rejects non-positive cash", "[portfolio][reset]") {
    qant::Portfolio portfolio(10'000.0, 2);

    REQUIRE_THROWS_AS(portfolio.reset(0.0), std::invalid_argument);
    REQUIRE_THROWS_AS(portfolio.reset(-1.0), std::invalid_argument);
}

// ---------------------------------------------------------------------------
// Core behaviour
// ---------------------------------------------------------------------------

TEST_CASE("value of a held position at its purchase price", "[portfolio][value]") {
    qant::Portfolio portfolio(1'000.0, 1);
    portfolio.applyTrade(qant::Trade{0, 0, 3.0, 300.0, 0.0});  // cash $100

    // $100 + 3 x $300 = $1,000
    const std::vector<double> prices{300.0};
    REQUIRE_THAT(portfolio.cash(), WithinRel(100.0, 1e-12));
    REQUIRE_THAT(portfolio.value(prices), WithinRel(1'000.0, 1e-12));
}

TEST_CASE("buys and sells move cash and shares, including commission", "[portfolio][trade]") {
    qant::Portfolio portfolio(10'000.0, 1);

    // Buy 10 @ $50 with $1 commission: cash $10,000 - ($500 + $1) = $9,499
    portfolio.applyTrade(qant::Trade{0, 0, 10.0, 50.0, 1.0});
    REQUIRE_THAT(portfolio.cash(), WithinRel(9'499.0, 1e-12));
    REQUIRE(portfolio.shares()[0] == 10.0);

    // Sell 4 @ $60 with $1 commission: cash $9,499 + ($240 - $1) = $9,738
    portfolio.applyTrade(qant::Trade{1, 0, -4.0, 60.0, 1.0});
    REQUIRE_THAT(portfolio.cash(), WithinRel(9'738.0, 1e-12));
    REQUIRE(portfolio.shares()[0] == 6.0);
}

TEST_CASE("a missing price for a held symbol throws", "[portfolio][value]") {
    qant::Portfolio portfolio(1'000.0, 2);
    portfolio.applyTrade(qant::Trade{0, 0, 2.0, 100.0, 0.0});

    const std::vector<double> prices{kNaN, 50.0};
    REQUIRE_THROWS_AS(portfolio.value(prices), std::invalid_argument);
}

TEST_CASE("overspend ($1,000, buy 10 @ $150) throws runtime error", "[portfolio][trade]") {
    qant::Portfolio portfolio(1'000.0, 1);
    const qant::Trade trade{0, 0, 10.0, 150.0, 0.0};  // costs $1,500 with $1,000 cash

    REQUIRE_THROWS_AS(portfolio.applyTrade(trade), std::runtime_error);
}

TEST_CASE("cash tolerance: tiny shortfalls pass, larger ones throw", "[portfolio][trade]") {
    SECTION("within tolerance: cash ends at -$0.0000005") {
        qant::Portfolio portfolio(1'000.0, 1);
        REQUIRE_NOTHROW(portfolio.applyTrade(qant::Trade{0, 0, 1.0, 1'000.0, 0.0000005}));
        REQUIRE_THAT(portfolio.cash(), WithinAbs(-0.0000005, 1e-12));
    }

    SECTION("beyond tolerance: cash would end at -$0.000002") {
        qant::Portfolio portfolio(1'000.0, 1);
        REQUIRE_THROWS_AS(portfolio.applyTrade(qant::Trade{0, 0, 1.0, 1'000.0, 0.000002}),
                          std::runtime_error);
    }
}

TEST_CASE("a rejected reset leaves the portfolio unchanged", "[portfolio][reset]") {
    qant::Portfolio portfolio(10'000.0, 2);
    portfolio.applyTrade(qant::Trade{0, 1, 5.0, 100.0, 0.0});  // cash $9,500, 5 shares of symbol 1

    REQUIRE_THROWS_AS(portfolio.reset(-1.0), std::invalid_argument);

    REQUIRE_THAT(portfolio.cash(), WithinRel(9'500.0, 1e-12));
    REQUIRE(portfolio.shares()[0] == 0.0);
    REQUIRE(portfolio.shares()[1] == 5.0);
}