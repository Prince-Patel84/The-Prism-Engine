#include "SupportResistance.h"
#include <iostream>

using namespace std;

vector<Level> SupportResistance::detectSwingLevels(const vector<Candle>& data, int window) {
    vector<Level> levels;
    size_t n = data.size();

    for (size_t i = window; i < n - window; i++) {
        bool isSupport = true;
        bool isResistance = true;

        for (size_t j = i - window; j <= i + window; j++) {
            if (j == i) continue;
            if (data[j].low < data[i].low) {
                isSupport = false;
            }
            if (data[j].high > data[i].high) {
                isResistance = false;
            }
        }

        if (isSupport) {
            Level mySupport;
            mySupport.isSupport = true;
            mySupport.price = data[i].low;
            mySupport.startIndex = static_cast<int>(i + window);
            mySupport.brokenIndex = -1;
            
            for (size_t k = i + window + 1; k < n; k++) {
                if (data[k].close < mySupport.price) {
                    mySupport.brokenIndex = static_cast<int>(k);
                    break;
                }
            }
            levels.push_back(mySupport);
        }
        
        if (isResistance) {
            Level myResistance;
            myResistance.isSupport = false;
            myResistance.price = data[i].high;
            myResistance.startIndex = static_cast<int>(i + window);
            myResistance.brokenIndex = -1;
            
            for (size_t k = i + window + 1; k < n; k++) {
                if (data[k].close > myResistance.price) {
                    myResistance.brokenIndex = static_cast<int>(k);
                    break;
                }
            }
            levels.push_back(myResistance);
        }
    }

    return levels;
}
