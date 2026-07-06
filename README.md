<div align="center">
  <h1>The Prism Engine</h1>
  <p><strong>A Hybrid Quantitative Backtesting Engine & Interactive Portfolio Visualizer</strong></p>

  [![Language](https://img.shields.io/badge/Language-C++17%20%7C%20Python%203.10-blue.svg)](#)
  [![Library](https://img.shields.io/badge/Library-Lightweight--Charts%20v3.8-orange.svg)](#)
  [![Status](https://img.shields.io/badge/Status-Beta-brightgreen.svg)](#)
  [![Live Demo](https://img.shields.io/badge/Demo-Interactive%20Replay-ff69b4?style=for-the-badge&logo=google-chrome)](https://Prince-Patel84.github.io/The-Prism-Engine/replay.html)

  <br />

  <img src="assets/hero_image.png" alt="The Prism Engine in Action" width="100%" style="border-radius: 8px; box-shadow: 0 4px 8px rgba(0,0,0,0.2);">

  <br />
</div>

## 📖 Table of Contents
- [The Product Demonstration](#product-demo)
- [The Story of Prism](#story-of-prism)
- [System Architecture & Codebase](#architecture)
- [Quick Start: Build & Run](#quick-start)
- [System Status & Roadmap](#roadmap)

---

<a id="product-demo"></a>
## 📽️ The Product Demonstration

Imagine you have a quantitative trading idea. How do you know if it will survive the real-world market, or if it's just a theoretical money-loser? 

**The Prism Engine** is a realistic, hybrid C++ and Python framework designed to backtest financial strategies against high-resolution historical market wicks with institutional rigor.

### The Live Interactive Dashboard
Instead of squinting at raw terminal output or static plots, Prism generates a fully interactive, lightweight Web Dashboard where you can inspect your portfolio's performance.

<div align="center">
  <img src="assets/dashboard_overview.png" alt="Dashboard Overview" width="90%">
  <p><em>The interactive UI showing the asset selector, real-time PnL, and the timeline scrubber.</em></p>
</div>

### 🌟 Core Capabilities
- ⚡ **High-Speed C++ Simulator:** A compiled execution engine that simulates multi-asset portfolios using raw OHLCV market data.
- 🎯 **Volatility-Adjusted Risk (Wilder's ATR):** Stop-loss and take-profit thresholds that dynamically size themselves according to the asset's volatility at the moment of entry.
- ⚖️ **Real-World Market Physics:** Custom slippage modeling, gap execution, and standard brokerage fee calculators.
- 🏦 **Regional Taxation Models (Beta):** Integrated Indian market tax parameters, applying Securities Transaction Tax (STT), GST, and Exchange charges strictly to the Sell-side of trades.
- 📊 **Interactive HTML5 Visualizer:** Powered by TradingView's Lightweight Charts, displaying animated trade markers, volatility bands, and dynamic trailing stop-loss channels.

---

<a id="story-of-prism"></a>
## 📖 The Story of Prism: Building a Trading Engine From Scratch

If you have a basic understanding of C++ and want to learn how real-world quantitative systems are designed, this is the story of how we built **Prism**, the engineering hurdles we ran into, and how we solved them step-by-step.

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

> [!WARNING]
> **The Problem:** In a coding sandbox, this works. In the real market, **you can never buy exactly at the Close price of the candle that triggered the signal.** By the time the candle closes and your computer processes the signal, the market has moved. 

**The Prism Solution (Execution Phase):** We decoupled **Signal Generation** from **Trade Execution**. 
*   Signals are generated at the end of candle `i-1`.
*   Execution occurs at the **Open price** of candle `i` (the next candle), introducing a realistic delay.

---

### Act II: The Friction of Reality (Slippage & Taxes)
Many retail traders build backtesters that show 100% returns, only to blow up their accounts in live trading. They forgot the silent killers: **Slippage** and **Taxes**.

> [!NOTE]
> If you want to buy a stock, you don't always get it at the advertised price. If you place a large order, you push the price up. If you panic sell, you sell lower.

**The Prism Solution (Gap & Slippage Physics):**
We added a configurable slippage penalty to every order:
*   $\text{Actual Buy Price} = \text{Open Price} \times \left(1 + \frac{\text{Slippage \%}}{100}\right)$
*   $\text{Actual Sell Price} = \text{Open Price} \times \left(1 - \frac{\text{Slippage \%}}{100}\right)$

Furthermore, if you trade in India, the government levies taxes. We implemented the exact brokerage calculations for Zerodha (India's largest retail broker):
*   **Brokerage:** Flat ₹20 per order.
*   **STT (Securities Transaction Tax):** 0.1% charged **only when selling** equity shares.
*   **GST:** 18% charged on the brokerage + transaction fees.

---

### Act III: The Circular Sizing Loop & Dynamic Risk
To manage risk, we don't use fixed currency stop-losses. We use the **Average True Range (ATR)** to measure volatility. If a stock is highly volatile, we give it wider breathing room; if it's quiet, we tighten our stops.

Initially, we wrote a loop that checked ATR on every candle and updated the stop-loss mid-trade. 

<div align="center">
  <img src="assets/img_exit_gap_bug.png" alt="Exit Gap Bug" width="70%">
  <p><em>Notice how the candle wick exits the trade but visually doesn't touch the bottom of the green Take-Profit zone.</em></p>
</div>

> [!CAUTION]
> **The Bug:** As the stock went sideways, volatility contracted. The ATR shrank, causing the C++ engine to dynamically move the stop-loss closer to the price. The engine exited the trade early, but the visualizer drew a static box based on the entry ATR. This created a massive visual gap!

**The Prism Solution (Locked Entry Risk):**
We refactored the engine to calculate and **lock** the target distances *once* at the moment of entry. 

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

> [!IMPORTANT]
> If `calculateRSI` uses the Close price of the candle at `currentIndex`, and you are evaluating this at the *beginning* (Open) of that same candle, you are cheating. You are using the closing price of the day before the day has even finished!

**The Prism Solution (Strict Gating):**
We audited the strategy loops. Any reference to indicators or prices must be offset by `-1`:

```cpp
// Strict Gating: No access to the current candle's future data
double lastClosedClose = data[currentIndex - 1].close;
double lastClosedRsi = rsiList[currentIndex - 1];
```

---

### Act V: Portfolios & Scaling (Strategy State Isolation)
When running a backtest on a single stock, a strategy can hold class-level variables. But when you backtest a portfolio of 3 stocks (`RELIANCE`, `TCS`, `INFY`), a single shared strategy object will overwrite its own memory. `RELIANCE` might buy, and suddenly `TCS` thinks it is holding a position too!

**The Prism Solution (Dynamic Factories):**
We refactored the C++ main driver to isolate strategy memory by spawning a distinct strategy object per asset:

```cpp
for (auto const& pair : portfolioData) {
    string tickerName = pair.first;
    // Spawn isolated strategy instance for this ticker
    Strategy* strategy = createStrategy(strategyType, config, tickerName);
    SimulationResult res = tester.runSimulation(startingBalance, strategy, pair.second, ...);
    delete strategy; // Clean up memory
}
```

---

### Act VI: Interactive Trailing Visuals
Even with the backend fixed, drawing a flat box for a trailing stop-loss is visually confusing. In reality, a trailing stop-loss **trails** the price—it moves as the market moves in your favor, locking in profits.

We rewrote the visualizer in JavaScript to trace the execution history of the C++ run, generating a dynamic coordinate path for Lightweight Charts.

<div align="center">
  <img src="assets/img_trailing_sl_success.png" alt="Trailing SL Success" width="90%">
  <p><em>The dynamic red stop-loss line stepping down as the stock drops, with the final exit candle wick hitting the limit exactly.</em></p>
</div>

---

<a id="architecture"></a>
## 🛠️ System Architecture & Codebase

```mermaid
graph TD
    A[yFinance Data Downloader] -->|CSV OHLCV Data| B(C++ Portfolio Engine)
    C[External Signals / Future AI] -->|CSV Signal Log| B
    B -->|C++ Trade Execution Engine| D{Risk & Physics Engine}
    D -->|GST/STT Taxes| E[Realized Profit/Loss]
    D -->|Gap Slippage Physics| E
    D -->|Wilder's ATR Risk Limits| E
    E -->|Trades CSV Output| F(Python HTML Parser)
    F -->|Serialized JSON Payload| G[Interactive HTML5 Dashboard]
```

### Repository Map
*   `/src/`
    *   **main.cpp**: Driver program that loads configurations and manages the portfolio simulation.
    *   **Backtester.cpp**: Core simulator executing the order logs, calculating trailing ATR bounds, and deducting taxes.
    *   **Strategy.cpp**: Strategy subclasses, including `MyCustomStrategy` and `AgenticOracleStrategy`.
    *   **Indicators.cpp**: Implementations of financial math functions.
*   `/scripts/`
    *   **download_data.py**: Parallel yFinance scraper.
    *   **generate_replay.py**: Processes trade logs and serializes JSON data into the HTML visualizer.
    *   **mock_ai_agent.py**: Script mimicking the output of an LLM agent analyzing market events.

---

<a id="quick-start"></a>
## 🚀 Quick Start: Build & Run

### Prerequisites
*   A C++17 compatible compiler (e.g., MSVC on Windows, GCC/Clang on Linux)
*   CMake (v3.15+)
*   Python 3.8+ with `pandas` and `yfinance`

### 1. Install Python dependencies
```bash
pip install pandas yfinance
```

### 2. Download Stock Data & Generate Test Signals
```bash
cd scripts
python download_data.py
python mock_ai_agent.py # (Generates sample signals for the engine)
```

### 3. Compile the C++ Engine
```bash
cd ..
mkdir build && cd build
cmake ..
cmake --build . --config Release
```

### 4. Run the Backtest
```bash
# Windows
.\Release\TradingToolkit.exe

# Linux/macOS
./TradingToolkit
```

### 5. View the Interactive Visualizer
```bash
cd ../scripts
python generate_replay.py
```
*Open `replay.html` in any web browser to view your results!*

---

<a id="roadmap"></a>
## 🚦 System Status & Roadmap

### 🟢 Core Execution Engine (Production-Ready)
- [x] **C++ Portfolio Simulator:** Decoupled order execution loop with locked ATR risk metrics.
- [x] **Indian Market Friction Physics:** Brokerage, GST, and STT applied accurately to Sell-side equity orders.

### 🟢 Interactive Visualizer (Production-Ready)
- [x] **Volatility Trailing Paths:** Stop-loss steps are calculated via C++ and rendered as dynamic coordinate paths in JS.
- [x] **Web Dashboard:** Dropdown asset switcher with lightweight client-side state swapping.

### 🔴 Future Integrations (Roadmap)
- [ ] **Live Broker API Execution:** Real-time webhooks and order placement via Zerodha Kite Connect API.
- [ ] **Agentic AI News Feed:** Pipeline to ingest and parse real-time LLM financial news sentiment.

<div align="center">
  <hr>
  <h3>Architected and Built by <a href="https://github.com/Prince-Patel84">Prince Patel</a></h3>
  <p><i>Pushing the boundaries of Quantitative Finance, C++ System Engineering, and Data Science.</i></p>
  
  <p>
    <a href="https://github.com/Prince-Patel84"><img src="https://img.shields.io/badge/GitHub-Prince--Patel84-181717?style=for-the-badge&logo=github" alt="GitHub"></a>
    <!-- Add your LinkedIn URL below! -->
    <a href="https://www.linkedin.com/in/prince-patel84/"><img src="https://img.shields.io/badge/LinkedIn-Connect-blue?style=for-the-badge&logo=linkedin" alt="LinkedIn"></a>
  </p>
</div>
