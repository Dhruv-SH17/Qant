#pragma once

#include <span>
#include <vector>
#include "qant/types.h"

namespace qant{

    void validateEquity(std::span<const double> equity);
    struct Metrics {
        double totalReturn;
        double cagr;
        double maxDrawdown;
        double annualVolatility;
        double sharpe;
        double sortino;
    };

    class MetricsAccumulator {

        public:
        explicit MetricsAccumulator(double riskFreeRate = 0.0, int periodsPerYear = 252);

        //Reset will start over at the first day
        void reset(double firstEquity);
        /*
        Proceed to add each day so we don't have to cycle through the entire equity
        list over and over.
        */
        void add(double equity);

        [[nodiscard]] Metrics finish(double years) const;

        private:
        double riskFreeRatePerPeriod_; //This is risk free rate / periods per year
        int periodsPerYear_;

        double firstEquity_;
        double prevEquity;

        //Welford method: running mean
        Index returnCount_; //Number of returns so far.
        double mean_;
        double sumSqDeviations_;

        //Sortino
        double downsideSumSq_; //sum of min(r - riskFreeRatePerPeriod_, 0)^2

        //drawdown
        double peak_;
        double maxDrawdown_; //0 or negative

    };


    [[nodiscard]] Metrics computeMetrics(std::span<const double> equity,
                                        double years,
                                        double riskFreeRate = 0.0,
                                        int periodsPerYear = 252);

}