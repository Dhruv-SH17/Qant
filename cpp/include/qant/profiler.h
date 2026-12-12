#pragma once

#include "qant/backtester.h"
#include <vector>

namespace qant {
    struct ProfileResult {
        double minMs = 0.0;
        double maxMs = 0.0;
        double medianMs = 0.0;
        double avgMs = 0.0;
        std::vector<double> timesMs;
    };

    ProfileResult profileBacktest(
        const BacktestConfig& config,
        Index nSymbols,
        const TableView& opens,
        const TableView& closes,
        const TableView& weights,
        int runs
    );
}