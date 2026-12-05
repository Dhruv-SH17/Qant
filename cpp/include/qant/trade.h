#pragma once
#include "qant/types.h"

namespace qant {
    
    struct Trade {
        Index day_ {};
        Index symbol_ {};
        double shares_ {};
        double price_ {};
        double commission_ {};

        
        Trade(Index day, Index symbol, double shares, double price, double commission)
        : day_(day), symbol_(symbol), shares_(shares), price_(price), commission_(commission) {}

    };

}