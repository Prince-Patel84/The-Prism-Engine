#include "Indicators.h"
#include <iostream>
#include <numeric>
#include <algorithm>
#include <cmath>

using namespace std;

vector<double> Indicators::calculateSMA(const vector<Candle>& data,
    int period) {
    vector<double> smaValues;

    size_t n = data.size();
    double sum = 0.0;
    for (size_t i = 0; i < n; i++) {
        if (i < (size_t)period - 1) {
            sum += data[i].close;
            smaValues.push_back(0.0);
        }
        else {
            sum += data[i].close;
            smaValues.push_back(sum / period);
            sum -= data[i - period + 1].close;
        }
    }

    return smaValues;
}

vector<double> Indicators::calculateEMA(const vector<Candle>& data,
    int period) {
    vector<double> emaValues;
    double multiplier = 2.0 / (period + 1);

    size_t n = data.size();

    for (size_t i = 0; i < n; i++) {
        if (i == 0) {
            emaValues.push_back(data[0].close);
            continue;
        }
        double todayEMA =
            (data[i].close - emaValues[i - 1]) * multiplier + emaValues[i - 1];
        emaValues.push_back(todayEMA);
    }

    return emaValues;
}

vector<double> Indicators::calculateATR(const vector<Candle>& data, int period) {
    vector<double> atr(data.size(), 0.0);
    if (data.size() < period) return atr;

    vector<double> tr(data.size(), 0.0);
    tr[0] = data[0].high - data[0].low;
    
    for (size_t i = 1; i < data.size(); i++) {
        double high_low = data[i].high - data[i].low;
        double high_pc = std::abs(data[i].high - data[i-1].close);
        double low_pc = std::abs(data[i].low - data[i-1].close);
        tr[i] = std::max({high_low, high_pc, low_pc});
    }

    double sum = 0.0;
    for (size_t i = 0; i < (size_t)period; i++) {
        sum += tr[i];
    }
    atr[period - 1] = sum / period;

    for (size_t i = period; i < data.size(); i++) {
        atr[i] = (atr[i - 1] * (period - 1) + tr[i]) / period;
    }
    return atr;
}

vector<double> Indicators::calculateRSI(const vector<Candle>& data, int period) {
    vector<double> rsi(data.size(), 0.0);
    if (data.size() <= period) return rsi;

    double avgGain = 0.0;
    double avgLoss = 0.0;

    // First period averages
    for (int i = 1; i <= period; i++) {
        double change = data[i].close - data[i-1].close;
        if (change > 0) avgGain += change;
        else avgLoss += std::abs(change);
    }
    
    avgGain /= period;
    avgLoss /= period;

    if (avgLoss == 0) rsi[period] = 100.0;
    else {
        double rs = avgGain / avgLoss;
        rsi[period] = 100.0 - (100.0 / (1.0 + rs));
    }

    // Wilder's Smoothing for the rest of the array
    for (size_t i = period + 1; i < data.size(); i++) {
        double change = data[i].close - data[i-1].close;
        double gain = (change > 0) ? change : 0.0;
        double loss = (change < 0) ? std::abs(change) : 0.0;

        avgGain = ((avgGain * (period - 1)) + gain) / period;
        avgLoss = ((avgLoss * (period - 1)) + loss) / period;

        if (avgLoss == 0) {
            rsi[i] = 100.0;
        } else {
            double rs = avgGain / avgLoss;
            rsi[i] = 100.0 - (100.0 / (1.0 + rs));
        }
    }
    return rsi;
}

BollingerBands Indicators::calculateBollingerBands(const vector<Candle>& data, int period, double stddevMultiplier) {
    BollingerBands bb;
    size_t n = data.size();
    bb.upper.assign(n, 0.0);
    bb.middle.assign(n, 0.0);
    bb.lower.assign(n, 0.0);

    if (n < (size_t)period) return bb;

    vector<double> sma = calculateSMA(data, period);
    bb.middle = sma;

    for (size_t i = period - 1; i < n; i++) {
        double mean = sma[i];
        double sumSq = 0.0;
        for (size_t j = i - period + 1; j <= i; j++) {
            sumSq += (data[j].close - mean) * (data[j].close - mean);
        }
        double stddev = std::sqrt(sumSq / period);

        bb.upper[i] = mean + (stddevMultiplier * stddev);
        bb.lower[i] = mean - (stddevMultiplier * stddev);
    }
    return bb;
}

map<double, double> Indicators::calculateFibonacciRetracement(double high,
    double low) {
    map<double, double> levels;

    double diff = high - low;

    levels[0.236] = low + (diff * 0.236);
    levels[0.382] = low + (diff * 0.382);
    levels[0.500] = low + (diff * 0.500);
    levels[0.618] = low + (diff * 0.618);

    return levels;
}
