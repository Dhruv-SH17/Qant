#pragma once
#include "qant/types.h"
#include "qant/trade.h"
#include <vector>
#include <span>

namespace qant {

    class Portfolio {
        
        public:
        Portfolio(double initialCash, Index nSymbols);
        
        double value(std::span<const double> prices) const;
        void applyTrade(const Trade& trade);
        void reset();
        void reset(double initialCash);
        double cash() const;
        std::span<const double> shares() const;

        private:
        double initialCash_ {};
        double cash_ {};
        std::vector<double> shares_ {};

    };

}