#pragma once


namespace qant {
    
    struct BacktestConfig{
    
        void validate() const;
        
        double initialCash = 10000;
        double cashBuffer = 0.02;
        double slippage;
        double commission;
        bool wholeShareSizing = false;
        
    };

}