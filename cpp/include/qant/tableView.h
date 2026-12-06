#pragma once
#include "qant/types.h"

#include <span>
#include <cassert>

namespace qant {

    class TableView{
        
        public:

        TableView(std::span<const double> data, Index nDays, Index nSymbols);
        
        inline Index nDays() const {
            return nDays_;
        }

        inline Index nSymbols() const {
            return nSymbols_;
        }

        inline double at(Index day, Index symbol) const{
            
            assert(day < nDays_ && symbol < nSymbols_);

            return data_[day * nSymbols_ + symbol];
        
        }
        std::span<const double> row(Index day) const{

            assert(day < nDays_);

            return data_.subspan(day * nSymbols_, nSymbols_);

        }

        private:
        std::span<const double> data_;
        Index nDays_;
        Index nSymbols_;

    };


}