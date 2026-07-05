#include "DataLoader.h"
#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <algorithm>

using namespace std;

vector<Candle> DataLoader::loadFromCSV(const string& filePath) {
    vector<Candle> data;
    // TODO: 
    // 1. Open the file
    // 2. Read line by line
    // 3. Parse date, open, high, low, close, volume
    // 4. Populate a Candle struct and add it to the 'data' vector

    ifstream inputFile(filePath);

    if(!inputFile.is_open()){
        cerr << "Error: could not open the file.\n";
        return data;
    }

    string line;
    getline(inputFile, line);
    bool hasAdjClose = false;
    if (count(line.begin(), line.end(), ',') == 6) hasAdjClose = true;

    while (getline(inputFile, line))
    {
        stringstream ss(line);
        string dateStr, openStr, highStr, lowStr, closeStr, volumeStr;
        getline(ss, dateStr, ',');
        getline(ss, openStr, ',');
        getline(ss, highStr, ',');
        getline(ss, lowStr, ',');
        getline(ss, closeStr, ',');
        if(hasAdjClose) getline(ss, closeStr, ',');
        getline(ss, volumeStr);

        try {
            double open, high, low, close, volume;
            open = stod(openStr);
            high = stod(highStr);
            low = stod(lowStr);
            close = stod(closeStr);
            volume = stod(volumeStr);

            Candle myCandle;
            myCandle.date = dateStr;
            myCandle.open = open;
            myCandle.high = high;
            myCandle.low = low;
            myCandle.close = close;
            myCandle.volume = volume;

            data.push_back(myCandle);
        } catch (...) {
            // Silently ignore malformed CSV rows (e.g. yfinance nulls)
            continue;
        }
    }

    inputFile.close();

    // Returning empty vector for now to allow compilation
    return data;
}
