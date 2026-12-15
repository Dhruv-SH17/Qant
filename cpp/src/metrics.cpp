#include "qant/metrics.h"
#include <stdexcept>

#include <cmath>
#include <limits>

void qant::validateEquity(std::span<const double> equity){
    if(equity.empty()){
        throw std::invalid_argument("Equity cannot be empty.");
    }
    if(equity.front() < 0.0) {
        throw std::invalid_argument("Equity can't be less than zero.");
    }
}

qant::MetricsAccumulator::MetricsAccumulator(double riskFreeRate, int periodsPerYear) {

    if (!std::isfinite(riskFreeRate)) {
        throw std::invalid_argument("Risk free rate must be a finite number.");
    }
    
    if (periodsPerYear < 1) {
        throw std::invalid_argument("Periods per year must be greater than or equal to 1.");
    }

    periodsPerYear_ = periodsPerYear;
    
    riskFreeRatePerPeriod_ = (riskFreeRate / periodsPerYear);
    
}

void qant::MetricsAccumulator::reset(double firstEquity) {
    if (!std::isfinite(firstEquity) || firstEquity <= 0.0) {
        throw std::invalid_argument("First Equity must be a finite number and above 0.");
    }

    firstEquity_ = firstEquity;
    prevEquity_ = firstEquity;
    
    returnCount_ = 0;
    mean_ = 0.0;
    sumSqDeviations_ = 0.0;
    
    downsideSumSq_ = 0.0;

    peak_ = firstEquity;
    maxDrawdown_ = 0.0;

}

void qant::MetricsAccumulator::add(double equity) {
    
    double todayReturn =  equity / prevEquity_ - 1;

    //Welford
    returnCount_ += 1;

    double delta = todayReturn - mean_;
    mean_ = mean_ + delta/returnCount_;
    sumSqDeviations_ = sumSqDeviations_ + delta * (todayReturn - mean_);

    //Downside
    double excess = todayReturn - riskFreeRatePerPeriod_;
    if (excess < 0.0) {
        downsideSumSq_ += excess * excess;
    }

    //Drawdown
    peak_ = std::max(peak_, equity);
    double drawdown = equity / peak_ - 1;
    maxDrawdown_ = std::min(drawdown, maxDrawdown_);
    
    prevEquity_ = equity;

}

qant::Metrics qant::MetricsAccumulator::finish(double years) const {

    if (returnCount_ < 2) {
        throw std::invalid_argument("Return Count can't be less than 2.");
    }

    if (!(years > 0)) {
        throw std::invalid_argument("Years must be greater than 0.");
    }


    double totalReturns = prevEquity_ / firstEquity_ - 1;

    double cagr = std::pow(prevEquity_ / firstEquity_, 1.0 / years) - 1;

    double standardDeviation = std::sqrt(sumSqDeviations_ / (returnCount_ - 1));

    double volatility = standardDeviation * std::sqrt(periodsPerYear_);

    double sharpe = std::numeric_limits<double>::quiet_NaN();
    double sortino = std::numeric_limits<double>::quiet_NaN();

    double downsideDeviation = std::sqrt(downsideSumSq_ / returnCount_);

    if (standardDeviation > 1e-8) {
        
        sharpe = (mean_ - riskFreeRatePerPeriod_) / standardDeviation * std::sqrt(periodsPerYear_);
        
    }

    if (downsideDeviation > 1e-8) {
        
        sortino = (mean_ - riskFreeRatePerPeriod_) / downsideDeviation * std::sqrt(periodsPerYear_);

    }

    return Metrics{totalReturns, cagr, maxDrawdown_, volatility, sharpe, sortino};

}

qant::Metrics qant::computeMetrics(std::span<const double> equity,
                                        double years,
                                        double riskFreeRate,
                                        int periodsPerYear) {

    if(equity.empty()) {
        throw std::invalid_argument("Equity can't be empty.");
    }

    MetricsAccumulator acc(riskFreeRate, periodsPerYear);

    acc.reset(equity.front());

    for (const auto e : equity.subspan(1)) {
        acc.add(e);
    }

    return acc.finish(years);


}