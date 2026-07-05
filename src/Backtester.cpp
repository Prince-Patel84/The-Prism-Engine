#include "Backtester.h"
#include "SupportResistance.h"
#include "Indicators.h"
#include <iostream>
#include <fstream>
#include <cmath>

using namespace std;

SimulationResult Backtester::runSimulation(double bal, Strategy* strategy, const vector<Candle>& data, FeeModel fees, RiskModel risk, const string& outFilename, const string& tradeType, bool enableLogging) {
    size_t n = data.size();
    double balance = bal;
    bool isHolding = false;
    bool isShorting = false;
    double buyPrice = 0.0;
    double shortPrice = 0.0;
    int currentQuantity = 0; // Tracks the position size
    double tradeEntryFees = 0.0; // Tracks fees paid upon entry to calculate net PnL
    double trailingDistance = 0.0;
    double takeProfitDistance = 0.0;
    
    // Performance Metrics
    int totalTrades = 0;
    int winningTrades = 0;
    double maxEquity = bal;
    double maxDrawdown = 0.0;
    
    // Trailing Stop Anchors
    double highestPrice = 0.0;
    double lowestPrice = 9999999.0;
    
    ofstream tradeLog;
    if (enableLogging) {
        tradeLog.open("../data/" + outFilename);
        tradeLog << "Datetime,Action,Price,LevelPrice,Quantity,PnL\n";
    }

    strategy->precompute(data);
    vector<Level> allLevels = SupportResistance::detectSwingLevels(data, strategy->getLookback());
    vector<double> atrList = Indicators::calculateATR(data, risk.atrPeriod);

    Signal pendingSignal = Signal::HOLD;

    for (size_t i = 0; i < n; i++) {
        // 🚨 MARGIN CALL / BANKRUPTCY CHECK 🚨
        if (balance <= 0.0) {
            if (enableLogging) cout << "\n🚨 MARGIN CALL: Account Balance dropped to <= 0! Simulation Terminated Early! 🚨\n";
            break;
        }

        double currentPrice = data[i].close;
        double openPrice = data[i].open;
        string dateStr = data[i].date;
        string timeStr = (dateStr.length() >= 19) ? dateStr.substr(11, 8) : "";
        
        // Use 2x ATR as the dynamic breathing room. If it's the first 14 candles, use a huge number.
        // Intraday tuning: SL = 1.5x ATR, TP = 2.5x ATR (allows it to trigger before 3:15 PM)
        // 🛑 STRICT AUDIT FIX: We MUST use atrList[i-1]. Using atrList[i] is look-ahead bias 
        // because we don't know the volatility of candle 'i' at the Open of candle 'i'!
        double currentATR = (i > 0) ? atrList[i-1] : atrList[i];
        
        // 🚀 REAL-WORLD EXECUTION: Execute Pending Signals at the OPEN of this candle
        if (pendingSignal == Signal::BUY) {
            if (isShorting) {
                // COVER SHORT
                isShorting = false;
                trailingDistance = 0.0;
                takeProfitDistance = 0.0;
                double actualCoverPrice = openPrice * (1.0 + (fees.slippagePercent / 100.0)); // Slippage (buy higher)
                double turnover = actualCoverPrice * currentQuantity;
                double exitFees = fees.brokeragePerOrder; // COVER is a BUY, no tax in India intraday/F&O
                
                double netPnl = (shortPrice - actualCoverPrice) * currentQuantity - tradeEntryFees - exitFees;
                balance += netPnl;
                totalTrades++;
                if (netPnl > 0) winningTrades++;
                
                double floor = -1;
                for(auto l : allLevels) { 
                    if(l.isSupport && l.startIndex + strategy->getLookback() <= i - 1 && (l.brokenIndex == -1 || l.brokenIndex > i - 1)) {
                        if (floor == -1 || abs(openPrice - l.price) < abs(openPrice - floor)) floor = l.price; 
                    }
                }
                if (enableLogging) tradeLog << dateStr << ",COVER," << actualCoverPrice << "," << floor << "," << currentQuantity << "," << netPnl << "\n";
            }
            bool canEnter = true;
            if (tradeType == "INTRADAY" && timeStr >= "15:00:00") canEnter = false;
            
            if (!isHolding && canEnter) {
                // ENTER LONG
                double actualBuyPrice = openPrice * (1.0 + (fees.slippagePercent / 100.0)); // Slippage (buy higher)
                buyPrice = actualBuyPrice;
                
                double tempTrailingDistance = (currentATR > 0.0) ? (currentATR * risk.stopLossATRMultiplier) : 9999.0;
                if (tempTrailingDistance <= 0.0) tempTrailingDistance = 9999.0;
                
                // 🚀 RISK-BASED POSITION SIZING 🚀
                double riskPerTrade = balance * risk.riskPerTradePercent; 
                int quantity = static_cast<int>(floor(riskPerTrade / tempTrailingDistance));
                double leverage = (tradeType == "SWING") ? 1.0 : risk.intradayLeverage;
                int maxQuantity = static_cast<int>(floor((balance * leverage) / buyPrice)); 
                if (quantity > maxQuantity) quantity = maxQuantity;
                double prevVolume = (i > 0) ? data[i-1].volume : data[i].volume;
                int maxLiquidity = static_cast<int>(floor(prevVolume * risk.maxVolumeCapPercent));
                if (quantity > maxLiquidity) quantity = maxLiquidity;
                
                if (quantity >= 1) {
                    currentQuantity = quantity;
                    isHolding = true;
                    highestPrice = buyPrice; // Reset anchor!
                    trailingDistance = tempTrailingDistance;
                    takeProfitDistance = (currentATR > 0.0) ? (currentATR * risk.takeProfitATRMultiplier) : 9999.0;
                    
                    double turnover = buyPrice * currentQuantity;
                    tradeEntryFees = fees.brokeragePerOrder; // BUY has no tax (STT) in India intraday/F&O
                    
                    double floor = -1;
                    for(auto l : allLevels) { 
                        if(l.isSupport && l.startIndex + strategy->getLookback() <= i - 1 && (l.brokenIndex == -1 || l.brokenIndex > i - 1)) {
                            if (floor == -1 || abs(buyPrice - l.price) < abs(buyPrice - floor)) floor = l.price; 
                        }
                    }
                    if (enableLogging) tradeLog << dateStr << ",BUY," << buyPrice << "," << floor << "," << currentQuantity << ",0\n";
                }
            }
        }
        
        if (pendingSignal == Signal::SELL) {
            if (isHolding) {
                // EXIT LONG
                isHolding = false;
                trailingDistance = 0.0;
                takeProfitDistance = 0.0;
                double actualSellPrice = openPrice * (1.0 - (fees.slippagePercent / 100.0)); // Slippage (sell lower)
                double turnover = actualSellPrice * currentQuantity;
                double exitFees = fees.brokeragePerOrder + (turnover * (fees.taxPercent / 100.0));
                
                double netPnl = (actualSellPrice - buyPrice) * currentQuantity - tradeEntryFees - exitFees;
                balance += netPnl;
                totalTrades++;
                if (netPnl > 0) winningTrades++;
                
                double ceiling = -1;
                for(auto l : allLevels) { 
                    if(!l.isSupport && l.startIndex + strategy->getLookback() <= i - 1 && (l.brokenIndex == -1 || l.brokenIndex > i - 1)) {
                        if (ceiling == -1 || abs(openPrice - l.price) < abs(openPrice - ceiling)) ceiling = l.price; 
                    }
                }
                if (enableLogging) tradeLog << dateStr << ",SELL," << actualSellPrice << "," << ceiling << "," << currentQuantity << "," << netPnl << "\n";
            }
            bool canEnter = true;
            if (tradeType == "INTRADAY" && timeStr >= "15:00:00") canEnter = false;
            
            if (!isShorting && canEnter) {
                // ENTER SHORT (Allowed in Futures/Derivatives swing trading)
                double actualShortPrice = openPrice * (1.0 - (fees.slippagePercent / 100.0)); // Slippage (sell lower)
                shortPrice = actualShortPrice;
                
                // 🚀 RISK-BASED POSITION SIZING 🚀
                double riskPerTrade = balance * risk.riskPerTradePercent; 
                double tempTrailingDistance = (currentATR > 0.0) ? (currentATR * risk.stopLossATRMultiplier) : 9999.0;
                if (tempTrailingDistance <= 0.0) tempTrailingDistance = 9999.0;
                int quantity = static_cast<int>(floor(riskPerTrade / tempTrailingDistance));
                double leverage = risk.intradayLeverage; 
                int maxQuantity = static_cast<int>(floor((balance * leverage) / shortPrice)); 
                if (quantity > maxQuantity) quantity = maxQuantity;
                double prevVolume = (i > 0) ? data[i-1].volume : data[i].volume;
                int maxLiquidity = static_cast<int>(floor(prevVolume * risk.maxVolumeCapPercent));
                if (quantity > maxLiquidity) quantity = maxLiquidity;
                
                if (quantity >= 1) {
                    currentQuantity = quantity;
                    isShorting = true;
                    lowestPrice = shortPrice; // Reset anchor!
                    trailingDistance = tempTrailingDistance;
                    takeProfitDistance = (currentATR > 0.0) ? (currentATR * risk.takeProfitATRMultiplier) : 9999.0;
                    
                    double turnover = shortPrice * currentQuantity;
                    tradeEntryFees = fees.brokeragePerOrder + (turnover * (fees.taxPercent / 100.0)); // SHORT is a SELL, has tax
                    
                    double ceiling = -1;
                    for(auto l : allLevels) { 
                        if(!l.isSupport && l.startIndex + strategy->getLookback() <= i - 1 && (l.brokenIndex == -1 || l.brokenIndex > i - 1)) {
                            if (ceiling == -1 || abs(shortPrice - l.price) < abs(shortPrice - ceiling)) ceiling = l.price; 
                        }
                    }
                    if (enableLogging) tradeLog << dateStr << ",SHORT," << shortPrice << "," << ceiling << "," << currentQuantity << ",0\n";
                }
            }
        }

        // Reset the signal because we executed it
        pendingSignal = Signal::HOLD;

        // 🕒 INTRADAY SQUARE-OFF 🕒
        if (tradeType == "INTRADAY" && timeStr >= risk.intradaySquareOffTime) {
            if (isHolding) {
                isHolding = false;
                trailingDistance = 0.0;
                takeProfitDistance = 0.0;
                // Broker squares you off at 15:15 sharp, which is the OPEN price of the 15:15 candle.
                double actualSellPrice = openPrice * (1.0 - (fees.slippagePercent / 100.0));
                double turnover = actualSellPrice * currentQuantity;
                double exitFees = fees.brokeragePerOrder + (turnover * (fees.taxPercent / 100.0));
                double netPnl = (actualSellPrice - buyPrice) * currentQuantity - tradeEntryFees - exitFees;
                balance += netPnl;
                totalTrades++;
                if (netPnl > 0) winningTrades++;
                if (enableLogging) tradeLog << dateStr << ",SELL," << actualSellPrice << ",-1," << currentQuantity << "," << netPnl << "\n";
            }
            if (isShorting) {
                isShorting = false;
                trailingDistance = 0.0;
                takeProfitDistance = 0.0;
                // Broker squares you off at 15:15 sharp, which is the OPEN price of the 15:15 candle.
                double actualCoverPrice = openPrice * (1.0 + (fees.slippagePercent / 100.0));
                double turnover = actualCoverPrice * currentQuantity;
                double exitFees = fees.brokeragePerOrder; // COVER is a BUY, no tax
                double netPnl = (shortPrice - actualCoverPrice) * currentQuantity - tradeEntryFees - exitFees;
                balance += netPnl;
                totalTrades++;
                if (netPnl > 0) winningTrades++;
                if (enableLogging) tradeLog << dateStr << ",COVER," << actualCoverPrice << ",-1," << currentQuantity << "," << netPnl << "\n";
            }
            continue; // Skip the strategy logic entirely until tomorrow morning!
        }
        
        // 🛡️ EMERGENCY TRAILING STOP-LOSS LOGIC 🛡️
        if (isHolding) {
            double stopLossPrice = highestPrice - trailingDistance;
            double takeProfitPrice = buyPrice + takeProfitDistance;
            
            bool hitStop = (data[i].low <= stopLossPrice);
            bool hitTarget = (data[i].high >= takeProfitPrice);
            
            if (hitStop || hitTarget) { // Dynamic Exit!
                isHolding = false;
                trailingDistance = 0.0;
                takeProfitDistance = 0.0;
                
                // Pessimistic execution with Gap Slippage Physics
                double triggerPrice;
                if (hitStop) {
                    triggerPrice = (data[i].open < stopLossPrice) ? data[i].open : stopLossPrice;
                } else {
                    triggerPrice = (data[i].open > takeProfitPrice) ? data[i].open : takeProfitPrice;
                }
                
                double actualSellPrice = triggerPrice * (1.0 - (fees.slippagePercent / 100.0));
                double turnover = actualSellPrice * currentQuantity;
                double exitFees = fees.brokeragePerOrder + (turnover * (fees.taxPercent / 100.0));
                double netPnl = (actualSellPrice - buyPrice) * currentQuantity - tradeEntryFees - exitFees;
                balance += netPnl;
                totalTrades++;
                if (netPnl > 0) winningTrades++;
                if (enableLogging) tradeLog << dateStr << ",SELL," << actualSellPrice << ",-1," << currentQuantity << "," << netPnl << "\n";
                continue; // Skip normal strategy if stop-loss triggers
            }
            // Update anchor using HIGH of the candle if we survived
            if (data[i].high > highestPrice) highestPrice = data[i].high;
        }
        
        if (isShorting) {
            double stopLossPrice = lowestPrice + trailingDistance;
            double takeProfitPrice = shortPrice - takeProfitDistance;
            
            bool hitStop = (data[i].high >= stopLossPrice);
            bool hitTarget = (data[i].low <= takeProfitPrice);
            
            if (hitStop || hitTarget) { // Dynamic Exit!
                isShorting = false;
                trailingDistance = 0.0;
                takeProfitDistance = 0.0;
                
                // Pessimistic execution with Gap Slippage Physics
                double triggerPrice;
                if (hitStop) {
                    triggerPrice = (data[i].open > stopLossPrice) ? data[i].open : stopLossPrice;
                } else {
                    triggerPrice = (data[i].open < takeProfitPrice) ? data[i].open : takeProfitPrice;
                }
                
                double actualCoverPrice = triggerPrice * (1.0 + (fees.slippagePercent / 100.0));
                double turnover = actualCoverPrice * currentQuantity;
                double exitFees = fees.brokeragePerOrder; // COVER is a BUY, no tax
                double netPnl = (shortPrice - actualCoverPrice) * currentQuantity - tradeEntryFees - exitFees;
                balance += netPnl;
                totalTrades++;
                if (netPnl > 0) winningTrades++;
                if (enableLogging) tradeLog << dateStr << ",COVER," << actualCoverPrice << ",-1," << currentQuantity << "," << netPnl << "\n";
                continue;
            }
            // Update anchor using LOW of the candle if we survived
            if (data[i].low < lowestPrice) lowestPrice = data[i].low;
        }

        pendingSignal = strategy->generateSignal(data, static_cast<int>(i));

        // 📉 TRACK DRAWDOWN 📉
        if (balance > maxEquity) maxEquity = balance;
        double drawdown = (maxEquity - balance) / maxEquity * 100.0;
        if (drawdown > maxDrawdown) maxDrawdown = drawdown;
    }
    
    // 🚨 EMERGENCY LIQUIDATION AT END OF SIMULATION 🚨
    if (isHolding) {
        double actualSellPrice = data.back().close * (1.0 - (fees.slippagePercent / 100.0));
        double turnover = actualSellPrice * currentQuantity;
        double exitFees = fees.brokeragePerOrder + (turnover * (fees.taxPercent / 100.0));
        double netPnl = (actualSellPrice - buyPrice) * currentQuantity - tradeEntryFees - exitFees;
        balance += netPnl;
        totalTrades++;
        if (netPnl > 0) winningTrades++;
        if (enableLogging) tradeLog << data.back().date << ",SELL," << actualSellPrice << ",-1," << currentQuantity << "," << netPnl << "\n";
    }
    if (isShorting) {
        double actualCoverPrice = data.back().close * (1.0 + (fees.slippagePercent / 100.0));
        double turnover = actualCoverPrice * currentQuantity;
        double exitFees = fees.brokeragePerOrder + (turnover * (fees.taxPercent / 100.0));
        double netPnl = (shortPrice - actualCoverPrice) * currentQuantity - tradeEntryFees - exitFees;
        balance += netPnl;
        totalTrades++;
        if (netPnl > 0) winningTrades++;
        if (enableLogging) tradeLog << data.back().date << ",COVER," << actualCoverPrice << ",-1," << currentQuantity << "," << netPnl << "\n";
    }
    
    if (enableLogging) tradeLog.close();
    
    SimulationResult res;
    res.finalBalance = balance;
    res.netProfit = balance - bal;
    res.totalTrades = totalTrades;
    res.winningTrades = winningTrades;
    res.winRate = (totalTrades > 0) ? (static_cast<double>(winningTrades) / totalTrades) * 100.0 : 0.0;
    res.maxDrawdownPercent = maxDrawdown;

    return res;
}
