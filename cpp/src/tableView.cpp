#include "qant/tableView.h"

#include <stdexcept>
#include <string>

qant::TableView::TableView(std::span<const double> data, Index nDays, Index nSymbols)
    : data_(data), nDays_(nDays), nSymbols_(nSymbols){

    if (nDays == 0 || nSymbols == 0){
        throw std::invalid_argument("Expected " + std::to_string(nDays * nSymbols) + " values (" + std::to_string(nDays)
        + " days x " + std::to_string(nSymbols) + " symbols), got " + std::to_string(data.size()));
    }

    if(data.size() != nDays * nSymbols){
    
        throw std::invalid_argument("Expected Data size: " + std::to_string(data.size())
        + ", got: " + std::to_string(nDays * nSymbols));
    
    }

}

