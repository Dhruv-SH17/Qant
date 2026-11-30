#include "qant/metrics.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <stdexcept>
#include <vector>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

TEST_CASE("max drawdown: worst fall from the running peak", "[metrics][drawdown]") {
    // $12,000 peak falls to $9,000: 9,000 / 12,000 - 1 = -0.25
    const std::vector<double> equity{10'000.0, 12'000.0, 9'000.0, 11'000.0};

    REQUIRE_THAT(qant::calculateMaxDrawdown(equity), WithinRel(-0.25, 1e-12));
}