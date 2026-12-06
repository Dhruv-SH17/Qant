#include "qant/backtestConfig.h"

#include <stdexcept>
#include <string>
#include <cmath>

void qant::BacktestConfig::validate() const {
    
    if(!(std::isfinite(slippage) && slippage >= 0.0)) {
        throw std::invalid_argument("Slippage cannot be NaN or less than 0. Got: " + std::to_string(slippage));
    }

    if(!(std::isfinite(initialCash) && initialCash > 0.0)) {
        throw std::invalid_argument("Initial Cash cannot be NaN or 0. Got: " + std::to_string(initialCash));
    }

    if (!(cashBuffer >= 0.0 && cashBuffer < 1.0)) {
        throw std::invalid_argument("Cash Buffer must be between [0, 1). Got: " + std::to_string(cashBuffer));
    }

    if (!(std::isfinite(commission) && commission >= 0.0)) {
        throw std::invalid_argument("Commission cannot be NaN or less than 0. Got: " + std::to_string(commission));
    }
    
}