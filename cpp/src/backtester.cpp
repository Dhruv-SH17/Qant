#include "qant/backtester.h"

#include "qant/constants.h"
#include <stdexcept>
#include <string>
#include <cmath>
#include <iostream>
qant::Backtester::Backtester(const BacktestConfig& config, Index nSymbols)
    : config_(config),
    portfolio_(config.initialCash, nSymbols),
    targetShares_(nSymbols, 0.0),
    changes_(nSymbols, 0.0) {
        
    config_.validate();
    
}

void qant::targetShares(
    const Portfolio& portfolio,
    std::span<const double> weights,
    std::span<const double> closes,
    const BacktestConfig& config,
    std::span<double> out) {


    assert(weights.size() == portfolio.shares().size());
    assert(closes.size() == portfolio.shares().size());
    
    const double investable = portfolio.value(closes) * (1.0 - config.cashBuffer);
    
    for (Index i = 0; i < portfolio.shares().size(); i++) {

        double target = weights[i] * investable / closes[i];
        
        if(std::isnan(target)) out[i] = portfolio.shares()[i];
        
        else if(config.wholeShareSizing == true) {
        
            double rounded = std::rint(target * 1e9) / 1e9;
        
            out[i] = std::floor(rounded);
        
        } else {
        
            out[i] = target;
        
        }
    }

}

bool qant::execute(Portfolio& portfolio,
    std::span<const double> targets,
    std::span<const double> opens,
    Index day,
    const BacktestConfig& config,
    std::span<double> changes,
    std::vector<Trade>& trades) {

    for(Index i = 0; i < portfolio.shares().size(); i++) {
        changes[i] = targets[i] - portfolio.shares()[i];
        if(std::abs(changes[i]) <= MIN_TRADE_SHARES) changes[i] = 0.0;
        if(changes[i] != 0.0 && std::isnan(opens[i])) {
            throw std::invalid_argument("Ticker: " + std::to_string(i) + " has no opening price on day: " + std::to_string(day));
        }
    }

    //sells
    for(Index i = 0; i < changes.size(); i++) {
         
        if (changes[i] < 0.0) {
            Trade t = Trade(day, i, changes[i], opens[i] * (1 - config.slippage), config.commission);
            portfolio.applyTrade(t);
            trades.push_back(t);
        }
    }

    //buys

    double totalCost = 0.0;
    int buys = 0;
    for(Index i = 0; i < changes.size(); i++) {
        if (changes[i] > 0.0) {
            totalCost += changes[i] * (opens[i] * (1 + config.slippage));
            buys += 1;
        }
    }
    double budget = portfolio.cash() - (config.commission * buys);

    if (totalCost > budget) {
        if (budget <= 0.0) {
            return true;
        }
        double resizeFactor = budget / totalCost;
        //resize shares to fit in the budget;
        for (Index i = 0; i < changes.size(); i++) {
            if(changes[i] <= 0.0) continue;
            changes[i] = changes[i] * resizeFactor;
            
            if (config.wholeShareSizing) {
                double rounded = std::rint(changes[i] * 1e9) / 1e9;
        
                changes[i] = std::floor(rounded);
        
            }

        }

    }

    for (Index i = 0; i < changes.size(); i++) {
        if(changes[i] <= 0.0) continue;
        double price = opens[i] * (1 + config.slippage);
        Trade t = Trade(day, i, changes[i], price, config.commission);
        portfolio.applyTrade(t);
        trades.push_back(t);
    }

    return false;

}
    