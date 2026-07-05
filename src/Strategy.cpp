#include <iostream>
#include <cmath>
#include "Strategy.h"
#include "SupportResistance.h"
#include "Indicators.h"
#include <algorithm>

using namespace std;

MyCustomStrategy::MyCustomStrategy(int slow, int fast, int lb) : slowSMA(slow), fastEMA(fast), lookback(lb) {}

void MyCustomStrategy::precompute(const std::vector<Candle>& data) {
    SlowSMA_line = Indicators::calculateSMA(data, slowSMA);
    FastEMA_line = Indicators::calculateEMA(data, fastEMA);
    rsi_line = Indicators::calculateRSI(data, 14);
    levels = SupportResistance::detectSwingLevels(data, lookback);
}

Signal MyCustomStrategy::generateSignal(const vector<Candle>& data, int currentIndex) {
    if (currentIndex < std::max({slowSMA, fastEMA, lookback, 15})) return Signal::HOLD;

    bool nearFloor = false;
    bool nearCeiling = false;

    for (auto Level : levels) {
        // Prevent Look-Ahead Bias: Only use levels formed before today, that haven't been broken YET!
        if (Level.startIndex + lookback <= currentIndex - 1 && 
           (Level.brokenIndex == -1 || Level.brokenIndex > currentIndex - 1)) {
            
            double todayPrice = data[currentIndex - 1].close;
            double distance = abs(todayPrice - Level.price);
            double maxDistance = todayPrice * 0.005; // 0.5% Zone

            if (distance <= maxDistance) {
                if (Level.isSupport) nearFloor = true;
                else nearCeiling = true;
            }
        }
    }

    // 🚀 RSI Momentum Filter 🚀
    double currentRSI = rsi_line[currentIndex - 1];
    bool isOverbought = (currentRSI >= 70.0); // Exhausted Buyers
    bool isOversold = (currentRSI <= 30.0);   // Exhausted Sellers

    if (FastEMA_line[currentIndex - 1] > SlowSMA_line[currentIndex - 1] && nearFloor && !isOverbought) {
        return Signal::BUY;
    }

    if (FastEMA_line[currentIndex - 1] < SlowSMA_line[currentIndex - 1] && nearCeiling && !isOversold) {
        return Signal::SELL;
    }

    return Signal::HOLD; // Default placeholder return
}

// ---------------------------------------------------------
// VOLATILITY SQUEEZE STRATEGY
// ---------------------------------------------------------
void VolatilitySqueezeStrategy::precompute(const std::vector<Candle>& data) {
    bb = Indicators::calculateBollingerBands(data, bbPeriod, bbStdDev);
    rsi = Indicators::calculateRSI(data, rsiPeriod);
    smaTrend = Indicators::calculateSMA(data, smaPeriod);
    
    bbWidthHistory.resize(data.size(), 0.0);
    for (size_t i = 0; i < data.size(); i++) {
        if (bb.middle[i] > 0) {
            bbWidthHistory[i] = (bb.upper[i] - bb.lower[i]) / bb.middle[i];
        }
    }
}

Signal VolatilitySqueezeStrategy::generateSignal(const std::vector<Candle>& data, int currentIndex) {
    if (currentIndex < std::max({bbPeriod, smaPeriod, rsiPeriod}) + 1) return Signal::HOLD;

    int i = currentIndex;
    
    double bbWidth = bbWidthHistory[i-1];
    
    if (bbWidth < squeezeThreshold) {
        if (data[i-1].close > smaTrend[i-1] && rsi[i-1] > momentumThreshold) {
            return Signal::BUY;
        }
        if (data[i-1].close < smaTrend[i-1] && rsi[i-1] < (100.0 - momentumThreshold)) {
            return Signal::SELL;
        }
    }
    
    return Signal::HOLD;
}

// ---------------------------------------------------------
// PANIC CAPITULATION STRATEGY
// ---------------------------------------------------------
void PanicCapitulationStrategy::precompute(const std::vector<Candle>& data) {
    atr = Indicators::calculateATR(data, atrPeriod);
    rsi = Indicators::calculateRSI(data, rsiPeriod);
}

Signal PanicCapitulationStrategy::generateSignal(const std::vector<Candle>& data, int currentIndex) {
    if (currentIndex < std::max(atrPeriod, rsiPeriod) + 1) return Signal::HOLD;

    int i = currentIndex;
    
    if (std::abs(data[i-1].close - data[i-1].open) > atr[i-1] * atrSpikeMultiplier) {
        if (rsi[i-1] < rsiOversold) {
            return Signal::BUY;
        }
        if (rsi[i-1] > rsiOverbought) {
            return Signal::SELL;
        }
    }

    return Signal::HOLD;
}

// ---------------------------------------------------------
// AGENTIC ORACLE STRATEGY
// ---------------------------------------------------------
#include <fstream>
#include <sstream>
#include <iostream>

void AgenticOracleStrategy::precompute(const std::vector<Candle>& data) {
    std::ifstream file(signalsFile);
    if (!file.is_open()) {
        std::cout << "[ORACLE] WARNING: Could not open AI signals file: " << signalsFile << std::endl;
        return;
    }
    std::string line;
    std::getline(file, line); // header
    while (std::getline(file, line)) {
        std::stringstream ss(line);
        std::string dt, ticker, action;
        std::getline(ss, dt, ',');
        std::getline(ss, ticker, ',');
        std::getline(ss, action, ',');
        
        // Handle carriage return
        if (!action.empty() && action.back() == '\r') action.pop_back();
        
        if (ticker == targetTicker) {
            if (action == "BUY") aiSignals[dt] = Signal::BUY;
            else if (action == "SHORT" || action == "SELL") aiSignals[dt] = Signal::SELL;
        }
    }
    std::cout << "[ORACLE] Loaded " << aiSignals.size() << " AI signals for " << targetTicker << std::endl;
}

Signal AgenticOracleStrategy::generateSignal(const std::vector<Candle>& data, int currentIndex) {
    if (currentIndex == 0) return Signal::HOLD;
    // We check the date of the candle that just closed
    std::string currentDt = data[currentIndex-1].date;
    
    if (aiSignals.find(currentDt) != aiSignals.end()) {
        std::cout << "[ORACLE] EXECUTING AI SIGNAL: " << currentDt << std::endl;
        return aiSignals[currentDt];
    }
    return Signal::HOLD;
}
