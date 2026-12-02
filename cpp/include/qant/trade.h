#pragma once
#include "types.h"

namespace qant {
    
    struct Trade {
        Index day {};
        Index symbol {};
        double shares {};
        double price {};
        double commission {};
    };
}