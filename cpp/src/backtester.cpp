#include "qant/backtester.h"

#include "qant/constants.h"
#include <stdexcept>
#include <string>
#include <cmath>
#include <iostream>
#include <algorithm>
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

void qant::Backtester::validate(const TableView& opens, const TableView& closes, const TableView& weights) const {

    if (opens.nDays() != closes.nDays()) {
    
        throw std::invalid_argument("Opens and Closes table's days don't match up. Closes: "
            + std::to_string(closes.nDays()) + ", Opens: " + std::to_string(opens.nDays()));
    
    } else if (weights.nDays() != closes.nDays()) {
    
        throw std::invalid_argument("Number of days in weights (" + std::to_string(weights.nDays())
            + ") table doesn't match with closes (" + std::to_string(closes.nDays()) + ") table.");
    
    }

    if (opens.nSymbols() != closes.nSymbols()) {
        
        throw std::invalid_argument("Opens and Closes table's symbols don't match up. Closes: "
            + std::to_string(closes.nSymbols()) + ", Opens: " + std::to_string(opens.nSymbols()));

    } else if (weights.nSymbols() != portfolio_.shares().size()) {
        
        throw std::invalid_argument("Number of symbols in weights (" + std::to_string(weights.nSymbols())
            + ") table doesn't match with portfolio shares (" + std::to_string(portfolio_.shares().size()) + ") table.");
    
        }

    if (opens.nSymbols() != portfolio_.shares().size()) {
        
        throw std::invalid_argument("Number of symbols in portfolio ("
            + std::to_string(portfolio_.shares().size()) + ") and opens ("
            + std::to_string(opens.nSymbols()) + ") don't match up.");
    
    }
    
    for (Index i = 0; i < weights.nDays(); i++) {

        std::span<const double> today = weights.row(i);
        double total = 0.0;
        
        for (Index j = 0; j < today.size(); j++) {
            
            if (!std::isnan(today[j])) {

                if(today[j] < 0.0) {
                    throw std::invalid_argument("Weight is less than 0 for symbol ("
                        + std::to_string(j) + "), on day: " + std::to_string(i));
                }

                if(today[j] > 0.0){

                    if(std::isnan(closes.at(i, j)) || closes.at(i, j) <= 0.0) {

                        throw std::invalid_argument("Weight is positive for symbol: ("
                            + std::to_string(j) + ") but there's not close price on day: (" + std::to_string(i) + ")");
                    
                        }

                }

                total += today[j];
            }

        }

        if (total > 1 + WEIGHT_TOLERANCE) {
        
            throw std::invalid_argument("Weights on day: " + std::to_string(i) + ", add up to be more than 1.0");
        
        }
    }
}

void qant::Backtester::run(TableView opens, TableView closes, TableView weights, BacktestResult& result){
    
    validate(opens, closes, weights);

    portfolio_.reset();
    hasPending_ = false;

    result.cash.clear();
    result.cash.reserve(weights.nDays());

    result.equity.clear();
    result.equity.reserve(weights.nDays());
    
    result.positions.clear();
    result.positions.reserve(weights.nDays()*weights.nSymbols());

    result.skippedBuyDays.clear();
    
    /*
    We don't know how many trades will occur so we can reserve the number of symbols * 50 to start.
    At best this saves us a few reallocations
    */
    
    result.trades.clear();
    result.trades.reserve(weights.nSymbols() * 50);
    for (Index day = 0; day < weights.nDays(); day++) {
        if (hasPending_) {
            bool skipped = execute(portfolio_, targetShares_, opens.row(day), day, config_, changes_, result.trades);
            hasPending_ = false;
            if(skipped) {
                result.skippedBuyDays.push_back(day);
            }
        }

        result.equity.push_back(portfolio_.value(closes.row(day)));
        result.cash.push_back(portfolio_.cash());
        
        const auto held = portfolio_.shares();
        result.positions.insert(result.positions.end(), held.begin(), held.end());

        //check if any of today's weights aren't NaN
        const auto weightsToday = weights.row(day);
        bool hasValidWeight = std::any_of(weightsToday.begin(), weightsToday.end(), [](const auto x){
            return !std::isnan(x);
        });

        if(hasValidWeight) {
            targetShares(portfolio_, weightsToday, closes.row(day), config_, targetShares_);
            hasPending_ = true;
        }

    }


}
