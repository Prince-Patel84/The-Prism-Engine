#pragma once
#include <vector>
#include "DataLoader.h"

struct Level {
    double price;
    bool isSupport;
    int startIndex;
    int brokenIndex; // -1 if never broken
};

class SupportResistance {
public:
    // TODO: Detect local swing highs and lows in a price series to find Support and Resistance levels
    // Inputs: data - vector of candles, window - number of candles on either side to confirm a swing point
    // Outputs: vector of Level structs containing price and type (support/resistance)
    static std::vector<Level> detectSwingLevels(const std::vector<Candle>& data, int window);
};
