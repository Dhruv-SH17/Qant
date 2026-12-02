#include "qant/metrics.h"
#include <stdexcept>

double qant::calculateMaxDrawdown(std::span<const double> equity){
    
    if(equity.empty()){
        throw std::invalid_argument("Equity cannot be empty.");
    }
    if(equity.front() < 0.0) {
        throw std::invalid_argument("Equity can't be less than zero.");
    }
    
    double highest = equity.front();
    double lowest = 0.0;
    
    for (const double& day : equity){
        
        if (day > highest) {
            highest = day;
        }
        
        const double drawdown = day / highest - 1.0;
        
        if (drawdown < lowest) {
            lowest = drawdown;
        }
    }
    return lowest;

}