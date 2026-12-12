#include "qant/profiler.h"


#include <algorithm>
#include <chrono>
#include <numeric>
#include <stdexcept>

qant::ProfileResult qant::profileBacktest(
        const BacktestConfig& config,
        Index nSymbols,
        const TableView& opens,
        const TableView& closes,
        const TableView& weights,
        int runs = 10) {
    
    if (runs < 0) {
        throw std::invalid_argument("Runs must be greater than 0.");
    }

    using clock = std::chrono::steady_clock;

    Backtester bt(config, nSymbols);
    BacktestResult res;
    //warm up run
    bt.run(opens, closes, weights, res);

    ProfileResult result;
    result.timesMs.reserve(static_cast<std::size_t>(runs));

    for (int i = 0; i < runs; ++i) {
        auto start = clock::now();
        bt.run(opens, closes, weights, res);
        auto end = clock::now();

        double ms = std::chrono::duration<double, std::milli>(end - start).count();

        result.timesMs.push_back(ms);
    }

    std::vector<double> sorted = result.timesMs;
    std::sort(sorted.begin(), sorted.end());

    double sum = std::accumulate(sorted.begin(), sorted.end(), 0.0);

    result.minMs = sorted.front();
    result.maxMs = sorted.back();

    result.avgMs = sum / static_cast<double>(runs);

    result.medianMs = (runs % 2 == 0) ? (sorted[runs / 2 - 1] + sorted[runs / 2]) / 2.0 : sorted[runs / 2];

    return result;

}