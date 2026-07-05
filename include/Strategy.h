#pragma once
#include <vector>
#include "DataLoader.h"
#include "DataLoader.h"
#include "SupportResistance.h"
#include "Indicators.h"

enum class Signal {
    BUY,
    SELL,
    HOLD
};

class Strategy {
public:
    virtual ~Strategy() = default;

    // Precompute indicators for the entire dataset ONCE
    virtual void precompute(const std::vector<Candle>& data) {}

    // Evaluate current market data and return a trading signal
    virtual Signal generateSignal(const std::vector<Candle>& data, int currentIndex) = 0;
    virtual int getLookback() const { return 10; }
};

// Example concrete strategy stub
class MyCustomStrategy : public Strategy {
private:
    int slowSMA;
    int fastEMA;
    int lookback;
    std::vector<double> SlowSMA_line;
    std::vector<double> FastEMA_line;
    std::vector<double> rsi_line;
    std::vector<Level> levels;
public:
    MyCustomStrategy(int slow, int fast, int lb);
    void precompute(const std::vector<Candle>& data) override;
    Signal generateSignal(const std::vector<Candle>& data, int currentIndex) override;
    int getLookback() const override { return lookback; }
};

class VolatilitySqueezeStrategy : public Strategy {
private:
    int bbPeriod;
    double bbStdDev;
    int rsiPeriod;
    int smaPeriod;
    double squeezeThreshold;
    double momentumThreshold;
    std::vector<double> bbWidthHistory;
    std::vector<double> rsi;
    std::vector<double> smaTrend;
    BollingerBands bb;
public:
    VolatilitySqueezeStrategy(int bbP, double bbStd, int rsiP, int smaP, double sqzThresh, double momThresh) 
        : bbPeriod(bbP), bbStdDev(bbStd), rsiPeriod(rsiP), smaPeriod(smaP), squeezeThreshold(sqzThresh), momentumThreshold(momThresh) {}
    void precompute(const std::vector<Candle>& data) override;
    Signal generateSignal(const std::vector<Candle>& data, int currentIndex) override;
};

class PanicCapitulationStrategy : public Strategy {
private:
    int rsiPeriod;
    int atrPeriod;
    double atrSpikeMultiplier;
    double rsiOversold;
    double rsiOverbought;
    std::vector<double> atr;
    std::vector<double> rsi;
public:
    PanicCapitulationStrategy(int rsiP, int atrP, double atrSpike, double rsiOs, double rsiOb)
        : rsiPeriod(rsiP), atrPeriod(atrP), atrSpikeMultiplier(atrSpike), rsiOversold(rsiOs), rsiOverbought(rsiOb) {}
    void precompute(const std::vector<Candle>& data) override;
    Signal generateSignal(const std::vector<Candle>& data, int currentIndex) override;
};

#include <string>
#include <map>

class AgenticOracleStrategy : public Strategy {
private:
    std::string signalsFile;
    std::string targetTicker;
    // Maps a Datetime string to a Signal
    std::map<std::string, Signal> aiSignals;
public:
    AgenticOracleStrategy(const std::string& filepath, const std::string& ticker) 
        : signalsFile(filepath), targetTicker(ticker) {}
    void precompute(const std::vector<Candle>& data) override;
    Signal generateSignal(const std::vector<Candle>& data, int currentIndex) override;
};
