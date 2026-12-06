#include "qant/tableView.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <stdexcept>
#include <vector>

using Catch::Matchers::WithinRel;

namespace {

// 3 days x 2 symbols of close prices, row-major:
//            symbol 0   symbol 1
//   day 0    $210.40    $48.10
//   day 1    $211.90    $48.35
//   day 2    $209.80    $48.02
const std::vector<double> kCloses{
    210.40, 48.10,
    211.90, 48.35,
    209.80, 48.02,
};

}  // namespace

TEST_CASE("table view reports its dimensions", "[table]") {
    const qant::TableView table(kCloses, 3, 2);

    REQUIRE(table.nDays() == 3);
    REQUIRE(table.nSymbols() == 2);
}

TEST_CASE("at reads one day and symbol", "[table]") {
    const qant::TableView table(kCloses, 3, 2);

    REQUIRE_THAT(table.at(0, 0), WithinRel(210.40, 1e-12));  // position 0
    REQUIRE_THAT(table.at(1, 1), WithinRel(48.35, 1e-12));   // 1 x 2 + 1 = position 3
    REQUIRE_THAT(table.at(2, 0), WithinRel(209.80, 1e-12));  // 2 x 2 + 0 = position 4
    REQUIRE_THAT(table.at(2, 1), WithinRel(48.02, 1e-12));   // last value, position 5
}

TEST_CASE("row returns one day's prices in symbol order", "[table]") {
    const qant::TableView table(kCloses, 3, 2);

    const auto day1 = table.row(1);
    REQUIRE(day1.size() == 2);
    REQUIRE_THAT(day1[0], WithinRel(211.90, 1e-12));
    REQUIRE_THAT(day1[1], WithinRel(48.35, 1e-12));

    const auto lastDay = table.row(2);
    REQUIRE(lastDay.size() == 2);
    REQUIRE_THAT(lastDay[0], WithinRel(209.80, 1e-12));
    REQUIRE_THAT(lastDay[1], WithinRel(48.02, 1e-12));
}

TEST_CASE("row is a view into the same data, not a copy", "[table]") {
    const qant::TableView table(kCloses, 3, 2);

    // Day 1 starts at position 2 of the original block.
    REQUIRE(table.row(1).data() == kCloses.data() + 2);
}

TEST_CASE("a single-day, single-symbol table works", "[table]") {
    const std::vector<double> one{100.0};
    const qant::TableView table(one, 1, 1);

    REQUIRE_THAT(table.at(0, 0), WithinRel(100.0, 1e-12));
    REQUIRE(table.row(0).size() == 1);
}

TEST_CASE("constructor rejects data of the wrong size", "[table]") {
    const std::vector<double> tooFew{210.40, 48.10, 211.90, 48.35, 209.80};
    const std::vector<double> tooMany{210.40, 48.10, 211.90, 48.35, 209.80, 48.02, 50.00};

    REQUIRE_THROWS_AS(qant::TableView(tooFew, 3, 2), std::invalid_argument);
    REQUIRE_THROWS_AS(qant::TableView(tooMany, 3, 2), std::invalid_argument);
}

TEST_CASE("constructor rejects zero days or zero symbols", "[table]") {
    const std::vector<double> empty{};

    REQUIRE_THROWS_AS(qant::TableView(empty, 0, 2), std::invalid_argument);
    REQUIRE_THROWS_AS(qant::TableView(empty, 3, 0), std::invalid_argument);
    REQUIRE_THROWS_AS(qant::TableView(empty, 0, 0), std::invalid_argument);
}