#pragma once
#include <vector>
#include "DataLoader.h"
#include "Strategy.h"

struct FeeModel {
    double brokeragePerOrder;
    double slippagePercent;
    double taxPercent;
};

struct RiskModel {
    double riskPerTradePercent;
    double stopLossATRMultiplier;
    double takeProfitATRMultiplier;
    double intradayLeverage;
    double maxVolumeCapPercent;
    std::string intradaySquareOffTime;
    int atrPeriod;
};

struct SimulationResult {
    double finalBalance;
    double netProfit;
    int totalTrades;
    int winningTrades;
    double winRate;
    double maxDrawdownPercent;
};

class Backtester {
public:
    SimulationResult runSimulation(double bal, Strategy* strategy, const std::vector<Candle>& data, FeeModel fees, RiskModel risk, const std::string& outFilename, const std::string& tradeType = "INTRADAY", bool enableLogging = true);
};
