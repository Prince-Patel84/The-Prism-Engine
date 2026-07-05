# The Prism Engine
### *A Hybrid Quantitative Backtesting Engine & Interactive Portfolio Visualizer*

[![Language](https://img.shields.io/badge/Language-C++17%20%7C%20Python%203.10-blue.svg)](#)
[![Library](https://img.shields.io/badge/Library-Lightweight--Charts%20v3.8-orange.svg)](#)
[![Status](https://img.shields.io/badge/Status-Beta-brightgreen.svg)](#)
[![Live Demo](https://img.shields.io/badge/Demo-Interactive%20Replay-ff69b4?style=for-the-badge&logo=google-chrome)](https://Prince-Patel84.github.io/The-Prism-Engine/replay.html)

---

## 📽️ The Product Demonstration

Imagine you have a quantitative trading idea or an AI Agent analyzing financial news feeds. How do you know if it will survive the real-world market, or if it's just a theoretical money-loser? 

**The Prism Engine** is a realistic, hybrid C++ and Python framework designed to backtest financial strategies and AI-driven news signals against high-resolution historical market wicks with institutional rigor.

### The Live Interactive Dashboard
Instead of squinting at raw terminal output or static plots, Prism generates a fully interactive, lightweight Web Dashboard where you can inspect your portfolio's performance.

> 🖼️ **[PLACEHOLDER: gif_dashboard_overview.gif]**
> *Insert a GIF here showing the user opening `replay.html`, selecting different tickers (RELIANCE, TCS, INFY) from the dropdown, scrubbing the timeline slider, and watching the candles and trailing stop-loss lines update in real-time.*

### Core Product Capabilities
*   **High-Speed C++ Simulator:** A compiled execution engine that simulates multi-asset portfolios using raw OHLCV market data.
*   **Volatilty-Adjusted Risk (Wilder's ATR):** Stop-loss and take-profit thresholds that dynamically size themselves according to the asset's volatility at the moment of entry.
*   **Real-World Market Physics:** Custom slippage modeling, gap execution, and standard brokerage fee calculators.
*   **Regional Taxation Models (Beta):** Integrated Indian market tax parameters, applying Securities Transaction Tax (STT), GST, and Exchange Transaction charges strictly to the Sell-side of trades (Intraday and F&O Frictions).
*   **Interactive HTML5 Visualizer:** Powered by TradingView's Lightweight Charts, displaying animated trade markers, volatility bands (Bollinger Bands), and dynamic trailing stop-loss channels.

---

## 📖 The Story of Prism: Building a Trading Engine From Scratch

If you have a basic understanding of C++ and want to learn how real-world quantitative systems are designed, this is the story of how we built **Prism**, the engineering hurdles we ran into, and how we solved them step-by-step.

```mermaid
graph TD
    A[yFinance Data Downloader] -->|CSV OHLCV Data| B(C++ Portfolio Engine)
    C[AI Agent News Signals] -->|CSV Signal Log| B
    B -->|C++ Trade Execution Engine| D{Risk & Physics Engine}
    D -->|GST/STT Taxes| E[Realized Profit/Loss]
    D -->|Gap Slippage Physics| E
    D -->|Wilder's ATR Risk Limits| E
    E -->|Trades CSV Output| F(Python HTML Parser)
    F -->|Serialized JSON Payload| G[Interactive HTML5 Dashboard]
```

---

### Act I: The Naive Simulator
Every trading engine starts with a simple loop. We load historical candles into a vector, loop through them chronologically, and execute a buy or sell signal when our indicators trigger:

```cpp
// A naive C++ loop
for (size_t i = 0; i < candles.size(); i++) {
    if (strategy.shouldBuy(candles[i])) {
        executeBuy(candles[i].close);
    }
}
```

**The Problem:** In a coding sandbox, this works. In the real market, **you can never buy exactly at the Close price of the candle that triggered the signal.** By the time the candle closes and your computer processes the signal, the market has moved. 

**The Prism Solution (Execution Phase):** We decoupled **Signal Generation** from **Trade Execution**. 
*   Signals are generated at the end of candle `i-1`.
*   Execution occurs at the **Open price** of candle `i` (the next candle), introducing a realistic delay.

---

### Act II: The Friction of Reality (Slippage & Taxes)
Many retail traders build backtesters that show 100% returns, only to blow up their accounts in live trading. They forgot the silent killers: **Slippage** and **Taxes**.

If you want to buy a stock, you don't always get it at the advertised price. If you place a large order, you push the price up. If you panic sell, you sell lower.

**The Prism Solution (Gap & Slippage Physics):**
We added a configurable slippage penalty to every order:
$$\text{Actual Buy Price} = \text{Open Price} \times \left(1 + \frac{\text{Slippage \%}}{100}\right)$$
$$\text{Actual Sell Price} = \text{Open Price} \times \left(1 - \frac{\text{Slippage \%}}{100}\right)$$

Furthermore, if you trade in India, the government levies taxes. We implemented the exact brokerage calculations for Zerodha (India's largest retail broker):
*   **Brokerage:** Flat ₹20 per order.
*   **STT (Securities Transaction Tax):** 0.1% charged **only when selling** equity shares (or entering short positions).
*   **GST:** 18% charged on the brokerage + transaction fees.

Now, a strategy must not only be directionally correct—it must beat the house fees to remain profitable.

---

### Act III: The Circular Sizing Loop & Dynamic Risk
To manage risk, we don't use fixed rupee stop-losses. We use the **Average True Range (ATR)** to measure volatility. If a stock is highly volatile, we give it wider breathing room; if it's quiet, we tighten our stops.

Initially, we wrote a loop that checked ATR on every candle and updated the stop-loss:
```cpp
double currentATR = atrList[i];
double stopLossPrice = entryPrice - (currentATR * 5.0); // 5x ATR Stop-loss
```

> 🖼️ **[PLACEHOLDER: img_exit_gap_bug.png]**
> *Insert a screenshot here showing a candle wick exiting a trade before it touches the bottom of the green Take-Profit zone, highlighting the visual gap bug.*

**The Bug:** As the stock went sideways, volatility contracted. The ATR shrank, which caused the C++ engine to **dynamically move the stop-loss and take-profit targets closer to the price mid-trade.** The C++ engine exited the trade early. But the visualizer drew a static box based on the entry ATR. This created a visual gap: the trade exited, but the candle wick never touched the boundary!

**The Prism Solution (Locked Entry Risk):**
We refactored the engine to calculate and **lock** the target distances *once* at the moment of entry. To prevent circular dependencies in position sizing (needing the stop-loss to calculate quantity, but needing quantity to calculate the trade), we decoupled the calculation order:

```cpp
// 1. Calculate temp risk using Entry ATR
double tempTrailingDistance = currentATR * risk.stopLossATRMultiplier;

// 2. Size position based on risk capital
int quantity = floor(riskPerTrade / tempTrailingDistance);

// 3. Lock boundaries strictly on execution
if (quantity >= 1) {
    isHolding = true;
    trailingDistance = tempTrailingDistance;
    takeProfitDistance = currentATR * risk.takeProfitATRMultiplier;
}
```

---

### Act IV: The Silent Killers (Look-Ahead Bias)
Look-ahead bias is when your code accidentally leaks future information into past decisions. It's easy to make a typo:
```cpp
// Naive indicator calculation
double currentRsi = calculateRSI(data, currentIndex); 
```
If `calculateRSI` uses the Close price of the candle at `currentIndex`, and you are evaluating this at the *beginning* (Open) of that same candle, you are cheating. You are using the closing price of the day before the day has even finished!

**The Prism Solution (Strict Gating):**
We audited the strategy loops. Any reference to indicators or prices must be offset by `-1`:
```cpp
// Strict Gating: No access to the current candle's future data
double lastClosedClose = data[currentIndex - 1].close;
double lastClosedRsi = rsiList[currentIndex - 1];
```

---

### Act V: Portfolios & Scaling (Strategy State Isolation)
When running a backtest on a single stock, a strategy can hold class-level variables (like `isHolding` or `entryPrice`). But what happens when you backtest a portfolio of 3 stocks (`RELIANCE`, `TCS`, `INFY`)?

If the strategy is a single shared object, the state of TCS will overwrite the state of Reliance. Reliance might buy, setting `isHolding = true`, and suddenly the TCS loop thinks it is holding a position too!

**The Prism Solution (Dynamic Factories):**
We refactored the C++ main driver to isolate strategy memory. Instead of sharing a single strategy instance, the engine spawns a distinct strategy object per asset inside the portfolio iteration loop:

```cpp
for (auto const& pair : portfolioData) {
    string tickerName = pair.first;
    // Spawn isolated strategy instance for this ticker
    Strategy* strategy = createStrategy(strategyType, slow, fast, lb, config, tickerName);
    
    SimulationResult res = tester.runSimulation(startingBalance, strategy, pair.second, ...);
    
    delete strategy; // Clean up memory to prevent leaks
}
```

---

### Act VI: Interactive Trailing Visuals
Even with the backend fixed, drawing a flat box for a trailing stop-loss is visually confusing. In reality, a trailing stop-loss **trails** the price—it moves up (in a long trade) or down (in a short trade) as the market moves in your favor, locking in profits.

We rewrote the visualizer in JavaScript to trace the execution history of the C++ run, generating a dynamic coordinate path for Lightweight Charts:

```javascript
// Dynamic SL path rendering in replay.html
if (zone.t.tp_path && zone.t.sl_path) {
    const tpData = zone.t.tp_path.filter(d => d.time <= end_time);
    const slData = zone.t.sl_path.filter(d => d.time <= end_time);
    zone.tpSeries.setData(tpData);
    zone.slSeries.setData(slData);
}
```

> 🖼️ **[PLACEHOLDER: img_trailing_sl_success.png]**
> *Insert a screenshot showing the dynamic red stop-loss line stepping down as the stock drops, with the final exit candle wick hitting the line exactly.*

---

## 🛠️ System Architecture & Codebase

### Repository Map
*   `/src/`
    *   [main.cpp](file:///d:/Code/Learning%20AT/src/main.cpp): Driver program that loads configurations, downloads/loads historical CSV files, and manages the portfolio simulation.
    *   [Backtester.cpp](file:///d:/Code/Learning%20AT/src/Backtester.cpp): Core simulator executing the order logs, calculating trailing ATR bounds, and deducting taxes.
    *   [Strategy.cpp](file:///d:/Code/Learning%20AT/src/Strategy.cpp): Strategy subclasses, including `MyCustomStrategy` (EMA/RSI breakout) and `AgenticOracleStrategy` (ingesting external AI CSV signals).
    *   [SupportResistance.cpp](file:///d:/Code/Learning%20AT/src/SupportResistance.cpp): Multi-window breakout levels calculator.
    *   [Indicators.cpp](file:///d:/Code/Learning%20AT/src/Indicators.cpp): Implementations of financial math functions (Wilder's ATR, RSI, EMAs).
*   `/scripts/`
    *   [download_data.py](file:///d:/Code/Learning%20AT/scripts/download_data.py): Parallel yFinance scraper providing high-resolution hourly candle files.
    *   [generate_replay.py](file:///d:/Code/Learning%20AT/scripts/generate_replay.py): Processes trade logs, maps indicator paths, and serializes JSON data into the HTML visualizer.
    *   [mock_ai_agent.py](file:///d:/Code/Learning%20AT/scripts/mock_ai_agent.py): A script mimicking the output of an LLM agent analyzing market events.

---

## 🚦 System Status & Roadmap

| Feature Area | Status | Notes |
| :--- | :--- | :--- |
| **C++ Portfolio Engine** | **Production-Ready** | Decoupled execution loop, locked risk metrics. |
| **Indian Friction Models** | **Production-Ready** | Brokerage, GST, STT applied to Sell orders. |
| **Volatilty Trailing Paths** | **Production-Ready** | Trailing SL steps are computed and rendered dynamically. |
| **Interactive Dashboard** | **Production-Ready** | Dropdown asset switcher with client-side state swapping. |
| **Live News Ingestion Feed** | <span style="color:#f59e0b">**Experimental (Beta)**</span> | Currently reads signals from static `ai_signals.csv` generated by mock script. |
| **Live Broker API Execution** | <span style="color:#ef4444">**Planned (Roadmap)**</span> | Planning integration with Zerodha Kite Connect API. |

---

## 🚀 How to Build & Run

### Prerequisites
*   A C++17 compatible compiler (e.g., MSVC on Windows, GCC/Clang on Linux)
*   CMake (v3.15+)
*   Python 3.8+ with `pandas` and `yfinance`

### Step 1: Install Python dependencies
```bash
pip install pandas yfinance
```

### Step 2: Download Stock Data & Generate AI Signals
Modify `config.txt` to list the tickers you want, then fetch data and run the mock agent:
```bash
cd scripts
python download_data.py
python mock_ai_agent.py
```

### Step 3: Compile the C++ Engine
```bash
cd ..
mkdir build && cd build
cmake ..
cmake --build . --config Release
```

### Step 4: Run the Backtest
Execute the compiled binary. It will read `config.txt` and simulate all assets:
```bash
# Windows
.\Release\TradingToolkit.exe

# Linux/macOS
./TradingToolkit
```

### Step 5: View the Interactive Visualizer
Generate the web interface and open it:
```bash
cd ../scripts
python generate_replay.py
# Open replay.html in any web browser!
```

---
*Developed with love for quantitative finance and system engineering.*
