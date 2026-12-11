#pragma once

#include "qant/types.h"
#include "qant/backtestConfig.h"
#include "qant/trade.h"
#include "qant/tableView.h"
#include "qant/portfolio.h"

#include <vector>
#include <span>


namespace qant {
    
    struct BacktestResult {
        /*
        All of these hold values for each day.
        Accessing any position for any symbol would be positions[day * nSymbols + s]
        */

        std::vector<double> equity;
        std::vector<double> cash;
        std::vector<double> positions;
        std::vector<Trade> trades;
        std::vector<Index> skippedBuyDays;
    
    };

    class Backtester {
        
        public:
        explicit Backtester(const BacktestConfig& config, Index nSymbols);
        
        void run(TableView opens, TableView closes, TableView weights, BacktestResult& result);
        void validate(const TableView& opens, const TableView& closes, const TableView& weights) const;

        private:
        const BacktestConfig config_;
        Portfolio portfolio_;
        std::vector<double> targetShares_;
        std::vector<double> changes_;
        bool hasPending_{false};

    };

    void targetShares(
        const Portfolio& portfolio,
        std::span<const double> weights,
        std::span<const double> closes,
        const BacktestConfig& config,
        std::span<double> out);


    bool execute(Portfolio& portfolio,
             std::span<const double> targets,
             std::span<const double> opens,
             Index day,
             const BacktestConfig& config,
             std::span<double> changes,
             std::vector<Trade>& trades);
    
}
