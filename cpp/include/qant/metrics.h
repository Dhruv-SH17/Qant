#pragma once

#include<span>
#include<vector>

namespace qant{
    

    double calculateMaxDrawdown(std::span<const double> equity);
    
}