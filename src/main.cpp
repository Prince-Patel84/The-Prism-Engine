#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <map>
#include <cstdlib> // Gives us the power to run terminal commands!
#include "DataLoader.h"
#include "Indicators.h"
#include "SupportResistance.h"
#include "Strategy.h"
#include "Backtester.h"

using namespace std;

Strategy* createStrategy(const string& type, int slow, int fast, int lb, map<string, string>& config, const string& currentTicker) {
    if (type == "SQUEEZE") {
        int bbP = config.count("BB_PERIOD") ? stoi(config["BB_PERIOD"]) : 20;
        double bbStd = config.count("BB_STDDEV") ? stod(config["BB_STDDEV"]) : 2.0;
        int rsiP = config.count("RSI_PERIOD") ? stoi(config["RSI_PERIOD"]) : 14;
        int smaP = config.count("SMA_TREND_PERIOD") ? stoi(config["SMA_TREND_PERIOD"]) : 200;
        double sqzThresh = config.count("SQUEEZE_THRESHOLD") ? stod(config["SQUEEZE_THRESHOLD"]) : 0.05;
        double momThresh = config.count("MOMENTUM_THRESHOLD") ? stod(config["MOMENTUM_THRESHOLD"]) : 50.0;
        return new VolatilitySqueezeStrategy(bbP, bbStd, rsiP, smaP, sqzThresh, momThresh);
    }
    if (type == "PANIC") {
        int rsiP = config.count("RSI_PERIOD") ? stoi(config["RSI_PERIOD"]) : 14;
        int atrP = config.count("ATR_PERIOD") ? stoi(config["ATR_PERIOD"]) : 14;
        double atrSpike = config.count("ATR_SPIKE_MULTIPLIER") ? stod(config["ATR_SPIKE_MULTIPLIER"]) : 2.0;
        double rsiOs = config.count("RSI_OVERSOLD") ? stod(config["RSI_OVERSOLD"]) : 30.0;
        double rsiOb = config.count("RSI_OVERBOUGHT") ? stod(config["RSI_OVERBOUGHT"]) : 70.0;
        return new PanicCapitulationStrategy(rsiP, atrP, atrSpike, rsiOs, rsiOb);
    }
    if (type == "ORACLE") {
        return new AgenticOracleStrategy("../data/ai_signals.csv", currentTicker);
    }
    return new MyCustomStrategy(slow, fast, lb);
}

map<string, string> loadConfig(const string& filename) {
    map<string, string> config;
    ifstream file(filename);
    string line;
    while (getline(file, line)) {
        size_t pos = line.find('=');
        if (pos != string::npos) {
            string key = line.substr(0, pos);
            string value = line.substr(pos + 1);
            if (!value.empty() && value.back() == '\r') value.pop_back();
            config[key] = value;
        }
    }
    return config;
}

int main() {
    // Determine output mode early if possible, but loadConfig is needed first
    map<string, string> config = loadConfig("../config.txt");
    string outputMode = config.count("OUTPUT_MODE") ? config["OUTPUT_MODE"] : "HUMAN";

    if (outputMode == "HUMAN") {
        cout << "--- Educational Algorithmic Trading Toolkit ---" << endl;
    }

    // 0. Load Central Config
    
    string tickersStr = config.count("TICKERS") ? config["TICKERS"] : "RELIANCE.NS";
    vector<string> tickers;
    size_t pos = 0;
    while ((pos = tickersStr.find(',')) != string::npos) {
        tickers.push_back(tickersStr.substr(0, pos));
        tickersStr.erase(0, pos + 1);
    }
    if (!tickersStr.empty()) tickers.push_back(tickersStr);

    string interval = config.count("INTERVAL") ? config["INTERVAL"] : "5m";
    bool shouldDownload = config.count("DOWNLOAD_DATA") && config["DOWNLOAD_DATA"] == "true";
    string tradeType = config.count("TRADE_TYPE") ? config["TRADE_TYPE"] : "INTRADAY";
    string strategyType = config.count("STRATEGY") ? config["STRATEGY"] : "CUSTOM";
    double startingBalance = config.count("STARTING_BALANCE") ? stod(config["STARTING_BALANCE"]) : 10000.0;
    
    FeeModel fees;
    fees.brokeragePerOrder = config.count("BROKERAGE_PER_ORDER") ? stod(config["BROKERAGE_PER_ORDER"]) : 20.0;
    fees.taxPercent = config.count("TAX_PERCENT") ? stod(config["TAX_PERCENT"]) : 0.03;
    fees.slippagePercent = config.count("SLIPPAGE_PERCENT") ? stod(config["SLIPPAGE_PERCENT"]) : 0.02;

    RiskModel risk;
    risk.riskPerTradePercent = config.count("RISK_PER_TRADE_PERCENT") ? stod(config["RISK_PER_TRADE_PERCENT"]) : 0.01;
    risk.stopLossATRMultiplier = config.count("STOP_LOSS_ATR_MULTIPLIER") ? stod(config["STOP_LOSS_ATR_MULTIPLIER"]) : 1.5;
    risk.takeProfitATRMultiplier = config.count("TAKE_PROFIT_ATR_MULTIPLIER") ? stod(config["TAKE_PROFIT_ATR_MULTIPLIER"]) : 2.5;
    risk.intradayLeverage = config.count("INTRADAY_LEVERAGE") ? stod(config["INTRADAY_LEVERAGE"]) : 5.0;
    risk.maxVolumeCapPercent = config.count("MAX_VOLUME_CAP_PERCENT") ? stod(config["MAX_VOLUME_CAP_PERCENT"]) : 0.05;
    risk.intradaySquareOffTime = config.count("INTRADAY_SQUARE_OFF_TIME") ? config["INTRADAY_SQUARE_OFF_TIME"] : "15:15:00";
    risk.atrPeriod = config.count("ATR_PERIOD") ? stoi(config["ATR_PERIOD"]) : 14;

    if (outputMode == "HUMAN") {
        cout << "Loaded Config: " << tickers.size() << " Assets (" << interval << ")\n";
    }

    // MASTER CONTROLLER: WAKE UP PYTHON!
    if (shouldDownload) {
        if (outputMode == "HUMAN") cout << "\n[Master Controller] Waking up Python to download new data...\n";
        int result = system("cd ../scripts && call venv\\Scripts\\activate.bat && python download_data.py && call venv\\Scripts\\deactivate.bat");
        if (result == 0) {
            if (outputMode == "HUMAN") cout << "[Master Controller] Python successfully downloaded the data! Back to C++...\n\n";
        } else {
            if (outputMode == "HUMAN") cout << "[Master Controller] WARNING: Python downloader ran into an error.\n\n";
        }
    }

    // 1. Load Data
    map<string, vector<Candle>> portfolioData;
    for (const string& t : tickers) {
        string dataPath = "../data/" + t + "_" + interval + ".csv";
        vector<Candle> historicalData = DataLoader::loadFromCSV(dataPath);
        if (historicalData.empty()) {
            cout << "WARNING: Data is empty for " << t << "!\n";
        } else {
            portfolioData[t] = historicalData;
        }
    }

    if (portfolioData.empty()) {
        cout << "ERROR: No data loaded for any ticker. Exiting." << endl;
        return 1;
    }

    // 2. Test Indicators (Conceptual Wiring)
    // vector<double> sma = Indicators::calculateSMA(historicalData, 14);
    // map<double, double> fibLevels = Indicators::calculateFibonacciRetracement(150.0, 100.0);

    // 3. Test Support/Resistance (Conceptual Wiring)
    // vector<Level> levels = SupportResistance::detectSwingLevels(historicalData, 5);

    if (outputMode == "HUMAN") cout << "\n--- [EXECUTING SIMULATION] ---\n";
    if (outputMode == "HUMAN") cout << "Running Portfolio simulation using Strategy: " << strategyType << "\n";
    
    // For CUSTOM strategy, we default these if not provided. Otherwise, they are ignored.
    int slow = config.count("CUSTOM_SLOW") ? stoi(config["CUSTOM_SLOW"]) : 100;
    int fast = config.count("CUSTOM_FAST") ? stoi(config["CUSTOM_FAST"]) : 10;
    int lb = config.count("CUSTOM_LOOKBACK") ? stoi(config["CUSTOM_LOOKBACK"]) : 20;

    Backtester tester;
    
    double totalPnL = 0;
    int totalTradesPort = 0;
    int winningTradesPort = 0;
    double maxDrawdownPort = 0.0;

    if (outputMode == "JSON") cout << "{\n  \"portfolio\": [\n";

    bool first = true;
    for (auto const& pair : portfolioData) {
        string tickerName = pair.first;
        string outFilename = tickerName + "_trades.csv";
        Strategy* strategy = createStrategy(strategyType, slow, fast, lb, config, tickerName);
        SimulationResult res = tester.runSimulation(startingBalance, strategy, pair.second, fees, risk, outFilename, tradeType, true);
        delete strategy;
        
        if (outputMode == "HUMAN") {
            cout << "--------------------------------------\n";
            cout << "Ticker         : " << tickerName << "\n";
            cout << "Net Profit     : " << res.netProfit << " INR\n";
            cout << "Win Rate       : " << res.winRate << "%\n";
            cout << "Total Trades   : " << res.totalTrades << "\n";
            cout << "Max Drawdown   : " << res.maxDrawdownPercent << "%\n";
        } else if (outputMode == "JSON") {
            if (!first) cout << ",\n";
            first = false;
            cout << "    {\n";
            cout << "      \"ticker\": \"" << tickerName << "\",\n";
            cout << "      \"netProfit\": " << res.netProfit << ",\n";
            cout << "      \"winRate\": " << res.winRate << ",\n";
            cout << "      \"totalTrades\": " << res.totalTrades << ",\n";
            cout << "      \"maxDrawdownPercent\": " << res.maxDrawdownPercent << "\n";
            cout << "    }";
        }

        totalPnL += res.netProfit;
        totalTradesPort += res.totalTrades;
        winningTradesPort += res.winningTrades;
        if (res.maxDrawdownPercent > maxDrawdownPort) maxDrawdownPort = res.maxDrawdownPercent;
    }
    
    double portWinRate = (totalTradesPort > 0) ? (static_cast<double>(winningTradesPort) / totalTradesPort) * 100.0 : 0.0;

    if (outputMode == "HUMAN") {
        cout << "--------------------------------------\n";
        cout << "Simulation Finished! Trades exported to CSVs.\n";
        cout << "Total Portfolio Profit: " << totalPnL << " INR\n";
        cout << "Portfolio Win Rate    : " << portWinRate << "%\n";
        cout << "Portfolio Trades      : " << totalTradesPort << "\n";
        cout << "Portfolio Max DD      : " << maxDrawdownPort << "%\n";
    } else if (outputMode == "JSON") {
        cout << "\n  ],\n";
        cout << "  \"summary\": {\n";
        cout << "    \"totalProfit\": " << totalPnL << ",\n";
        cout << "    \"portfolioWinRate\": " << portWinRate << ",\n";
        cout << "    \"totalTrades\": " << totalTradesPort << ",\n";
        cout << "    \"maxDrawdownPercent\": " << maxDrawdownPort << "\n";
        cout << "  }\n";
        cout << "}\n";
    }

    return 0;
}
