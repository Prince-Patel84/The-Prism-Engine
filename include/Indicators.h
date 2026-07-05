#pragma once
#include <vector>
#include <map>
#include "DataLoader.h" // For Candle struct

struct BollingerBands {
    std::vector<double> upper;
    std::vector<double> middle;
    std::vector<double> lower;
};

class Indicators {
public:
    // TODO: Calculate Simple Moving Average (SMA)
    // Inputs: data - vector of candles, period - number of periods for the SMA
    // Outputs: vector of double representing the SMA values corresponding to each candle
    static std::vector<double> calculateSMA(const std::vector<Candle>& data, int period);

    // TODO: Calculate Exponential Moving Average (EMA)
    // Inputs: data - vector of candles, period - number of periods for the EMA
    // Outputs: vector of double representing the EMA values
    static std::vector<double> calculateEMA(const std::vector<Candle>& data, int period);

    static std::vector<double> calculateATR(const std::vector<Candle>& data, int period = 14);

    static std::vector<double> calculateRSI(const std::vector<Candle>& data, int period = 14);

    static BollingerBands calculateBollingerBands(const std::vector<Candle>& data, int period = 20, double stddevMultiplier = 2.0);

    // TODO: Calculate Fibonacci retracement levels
    // Inputs: high - swing high price, low - swing low price
    // Outputs: map of standard Fib levels (e.g., 0.236, 0.382, 0.5, 0.618) to their price values
    static std::map<double, double> calculateFibonacciRetracement(double high, double low);
};
