#include "qant/metrics.h"
#include <stdexcept>


void qant::validateEquity(std::span<const double> equity){
    if(equity.empty()){
        throw std::invalid_argument("Equity cannot be empty.");
    }
    if(equity.front() < 0.0) {
        throw std::invalid_argument("Equity can't be less than zero.");
    }
}
