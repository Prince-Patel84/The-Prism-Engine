#pragma once
#include <string>
#include <vector>

struct Candle {
    std::string date;
    double open;
    double high;
    double low;
    double close;
    double volume;
};

class DataLoader {
public:
    // TODO: Load OHLCV data from a CSV file into a vector of Candle structs
    // Inputs: std::string filePath - path to the CSV file
    // Outputs: std::vector<Candle> - a vector containing the parsed candle data
    static std::vector<Candle> loadFromCSV(const std::string& filePath);
};
