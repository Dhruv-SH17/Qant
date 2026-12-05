#include "qant/portfolio.h"

#include <stdexcept>
#include <cmath>
#include <string>
#include <algorithm>
#include <cassert>
#include "qant/constants.h"

qant::Portfolio::Portfolio(double initialCash, Index nSymbols)
: shares_(nSymbols, 0.0){

    if(nSymbols == 0){
        throw std::invalid_argument("Symbols can't be 0.");
    }

    reset(initialCash);

}

void qant::Portfolio::applyTrade(const Trade& trade){

    assert(trade.symbol_ < shares_.size());


    shares_[trade.symbol_] += trade.shares_;
    cash_ -= (trade.shares_ * trade.price_) + trade.commission_;    
    if (cash_ < -CASH_TOLERANCE){
        throw std::runtime_error("Cash went negative (" + std::to_string(cash_) + ") after trade on day " + std::to_string(trade.day_) + ", symbol " + std::to_string(trade.symbol_));
    }
}

void qant::Portfolio::reset() {

    reset(initialCash_);

}

void qant::Portfolio::reset(double newInitialCash){

    if(newInitialCash <= 0.0){
        throw std::invalid_argument("Initial Cash must be positive.");
    }

    cash_ = newInitialCash;
    initialCash_ = newInitialCash;
    std::fill(shares_.begin(), shares_.end(), 0.0);

}

// Getters
double qant::Portfolio::cash() const {
    return cash_;
}

std::span<const double> qant::Portfolio::shares() const {
    return shares_;
}

double qant::Portfolio::value(std::span<const double> prices) const {

    if(prices.size() != shares_.size()){
        throw std::invalid_argument("Expected " + std::to_string(shares_.size()) + " prices, got " + std::to_string(prices.size()));
    }

    double total = 0.0;
    for(Index i = 0; i < shares_.size(); ++i){
        
        if(shares_[i] == 0.0) continue;
        
        if(std::isnan(prices[i])) {
            throw std::invalid_argument("Missing price for symbol: " + std::to_string(i));
        }

        total += shares_[i] * prices[i];
    }

    total += cash_;
    return total;

}