import os
import json
import pandas as pd
from datetime import datetime

def load_config():
    config = {}
    script_dir = os.path.dirname(os.path.abspath(__file__))
    config_path = os.path.join(script_dir, "..", "config.txt")
    if os.path.exists(config_path):
        with open(config_path, "r") as f:
            for line in f:
                if "=" in line and not line.strip().startswith("#"):
                    key, val = line.strip().split("=", 1)
                    config[key.strip()] = val.strip()
    return config

def main():
    config = load_config()
    tickers = [t.strip() for t in config.get("TICKERS", "RELIANCE.NS").split(",") if t.strip()]
    interval = config.get("INTERVAL", "1h")
    
    script_dir = os.path.dirname(os.path.abspath(__file__))
    data_dir = os.path.join(script_dir, "..", "data")
    
    ticker_payload = {}
    import bisect
    
    for ticker in tickers:
        ohlcv_path = os.path.join(data_dir, f"{ticker}_{interval}.csv")
        trades_path = os.path.join(data_dir, f"{ticker}_trades.csv")
        
        if not os.path.exists(ohlcv_path) or not os.path.exists(trades_path):
            print(f"Skipping {ticker}: files not found.")
            continue
            
        # Load OHLCV
        df = pd.read_csv(ohlcv_path)
        
        # Compute Indicators
        df['SMA20'] = df['Close'].rolling(window=20).mean()
        std = df['Close'].rolling(window=20).std()
        df['BB_UPPER'] = df['SMA20'] + 2 * std
        df['BB_LOWER'] = df['SMA20'] - 2 * std
        
        # Calculate Wilder's ATR
        df['prev_close'] = df['Close'].shift(1)
        df['tr0'] = abs(df['High'] - df['Low'])
        df['tr1'] = abs(df['High'] - df['prev_close'])
        df['tr2'] = abs(df['Low'] - df['prev_close'])
        df['tr'] = df[['tr0', 'tr1', 'tr2']].max(axis=1)
        
        tr_vals = df['tr'].values
        atr_vals = [0.0] * len(df)
        period = int(config.get("ATR_PERIOD", "14"))
        if len(df) >= period:
            atr_vals[period - 1] = sum(tr_vals[:period]) / period
            for i in range(period, len(df)):
                atr_vals[i] = (atr_vals[i - 1] * (period - 1) + tr_vals[i]) / period
        df['ATR'] = atr_vals
        
        # Build maps
        atr_map = {}
        for idx, row in df.iterrows():
            dt_str = str(row['Datetime'])
            try:
                if "+" in dt_str or "-" in dt_str[10:]:
                    dt = datetime.fromisoformat(dt_str)
                else:
                    fmt = "%Y-%m-%d %H:%M:%S" if " " in dt_str else "%Y-%m-%d"
                    dt = datetime.strptime(dt_str, fmt)
                ts = int(dt.timestamp())
                atr_map[ts] = float(row['ATR'])
            except Exception:
                continue
                
        # Build Chart Data
        chart_data = []
        sma_data = []
        bb_upper_data = []
        bb_lower_data = []
        
        for idx, row in df.iterrows():
            dt_str = str(row['Datetime'])
            try:
                if "+" in dt_str or "-" in dt_str[10:]:
                    dt = datetime.fromisoformat(dt_str)
                else:
                    fmt = "%Y-%m-%d %H:%M:%S" if " " in dt_str else "%Y-%m-%d"
                    dt = datetime.strptime(dt_str, fmt)
                ts = int(dt.timestamp())
                
                chart_data.append({
                    "time": ts,
                    "open": float(row['Open']),
                    "high": float(row['High']),
                    "low": float(row['Low']),
                    "close": float(row['Close'])
                })
                if not pd.isna(row['SMA20']):
                    sma_data.append({"time": ts, "value": float(row['SMA20'])})
                if not pd.isna(row['BB_UPPER']):
                    bb_upper_data.append({"time": ts, "value": float(row['BB_UPPER'])})
                if not pd.isna(row['BB_LOWER']):
                    bb_lower_data.append({"time": ts, "value": float(row['BB_LOWER'])})
            except Exception:
                continue
                
        # Load Trades
        trades_df = pd.read_csv(trades_path)
        trade_markers = []
        active_trades_list = []
        active_trade = None
        atr_keys = sorted(atr_map.keys())
        
        for _, row in trades_df.iterrows():
            dt_str = str(row['Datetime'])
            try:
                if "+" in dt_str or "-" in dt_str[10:]:
                    dt = datetime.fromisoformat(dt_str)
                else:
                    fmt = "%Y-%m-%d %H:%M:%S" if " " in dt_str else "%Y-%m-%d"
                    dt = datetime.strptime(dt_str, fmt)
                ts = int(dt.timestamp())
                
                action = row['Action']
                pnl = float(row['PnL'])
                qty = int(row['Quantity'])
                price = float(row['Price'])
                
                color = "#22c55e" if action in ["BUY", "COVER"] else "#ef4444"
                shape = "arrowUp" if action in ["BUY", "COVER"] else "arrowDown"
                position = "belowBar" if action in ["BUY", "COVER"] else "aboveBar"
                
                text = f"{action} @ {price:.2f}"
                if action in ["SELL", "COVER"] and pnl != 0:
                    pnl_str = f"+{pnl:.2f}" if pnl > 0 else f"{pnl:.2f}"
                    text += f" (PnL: {pnl_str})"
                    
                trade_markers.append({
                    "time": ts,
                    "position": position,
                    "color": color,
                    "shape": shape,
                    "text": text,
                    "pnl": pnl,
                    "action": action
                })
                
                if action in ["BUY", "SHORT"]:
                    atr = 0.0
                    idx = bisect.bisect_right(atr_keys, ts)
                    if idx > 0:
                        atr = atr_map[atr_keys[idx - 1]]
                    
                    sl_mult = float(config.get("STOP_LOSS_ATR_MULTIPLIER", "5.0"))
                    tp_mult = float(config.get("TAKE_PROFIT_ATR_MULTIPLIER", "10.0"))
                    sl_distance = atr * sl_mult
                    tp_distance = atr * tp_mult
                    
                    sl_price = price - sl_distance if action == "BUY" else price + sl_distance
                    tp_price = price + tp_distance if action == "BUY" else price - tp_distance
                    
                    active_trade = {
                        "entry_time": ts,
                        "entry_price": price,
                        "sl_price": sl_price,
                        "tp_price": tp_price,
                        "sl_distance": sl_distance,
                        "action": action
                    }
                elif action in ["SELL", "COVER"] and active_trade is not None:
                    sl_path = []
                    tp_path = []
                    trade_candles = [c for c in chart_data if c["time"] >= active_trade["entry_time"] and c["time"] <= ts]
                    
                    highest_price = active_trade["entry_price"]
                    lowest_price = active_trade["entry_price"]
                    
                    for c in trade_candles:
                        c_time = c["time"]
                        if active_trade["action"] == "BUY":
                            if c["high"] > highest_price:
                                highest_price = c["high"]
                            sl_val = highest_price - active_trade["sl_distance"]
                            tp_val = active_trade["tp_price"]
                        else:
                            if c["low"] < lowest_price:
                                lowest_price = c["low"]
                            sl_val = lowest_price + active_trade["sl_distance"]
                            tp_val = active_trade["tp_price"]
                            
                        sl_path.append({"time": c_time, "value": sl_val})
                        tp_path.append({"time": c_time, "value": tp_val})
                        
                    active_trades_list.append({
                        "time1": active_trade["entry_time"],
                        "time2": ts,
                        "entry_price": active_trade["entry_price"],
                        "sl_price": active_trade["sl_price"],
                        "tp_price": active_trade["tp_price"],
                        "sl_path": sl_path,
                        "tp_path": tp_path,
                        "action": active_trade["action"]
                    })
                    active_trade = None
            except Exception:
                continue
                
        ticker_payload[ticker] = {
            "chart_data": chart_data,
            "trades": trade_markers,
            "sma_data": sma_data,
            "bb_upper_data": bb_upper_data,
            "bb_lower_data": bb_lower_data,
            "active_trades": active_trades_list
        }
        
    if not ticker_payload:
        print("No ticker data succeeded load.")
        return
        
    first_ticker = list(ticker_payload.keys())[0]

    html_content = f"""<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <title>The Prism Engine - Live Replay</title>
    <script src="https://unpkg.com/lightweight-charts@3.8.0/dist/lightweight-charts.standalone.production.js"></script>
    <style>
        body {{
            background-color: #0f172a; color: #f8fafc; font-family: 'Inter', -apple-system, sans-serif;
            margin: 0; padding: 0; display: flex; flex-direction: column; height: 100vh;
        }}
        header {{
            padding: 10px 20px; background: #1e293b; border-bottom: 1px solid #334155;
            display: flex; flex-direction: column; gap: 10px;
        }}
        .top-row {{ display: flex; justify-content: space-between; align-items: center; }}
        .bottom-row {{ display: flex; align-items: center; gap: 15px; font-size: 13px; }}
        h1 {{ margin: 0; font-size: 20px; color: #38bdf8; font-weight: 600; }}
        .controls {{ display: flex; gap: 15px; align-items: center; }}
        button {{
            background: #3b82f6; color: white; border: none; padding: 8px 16px;
            border-radius: 6px; font-weight: bold; cursor: pointer; transition: 0.2s;
        }}
        button:hover {{ background: #2563eb; }}
        select {{
            background: #0f172a; color: #f8fafc; border: 1px solid #334155; padding: 6px 12px;
            border-radius: 6px; outline: none; cursor: pointer; font-weight: bold;
        }}
        .checkbox-container {{ display: flex; align-items: center; gap: 5px; color: #cbd5e1; }}
        .stats {{ display: flex; gap: 20px; font-size: 14px; font-weight: bold; }}
        .stat-box {{ background: #0f172a; padding: 6px 12px; border-radius: 6px; border: 1px solid #334155; }}
        #timeline {{ flex: 1; margin: 0 10px; cursor: pointer; }}
        #chart-container {{ flex: 1; position: relative; }}
        .positive {{ color: #22c55e; }}
        .negative {{ color: #ef4444; }}
    </style>
</head>
<body>
    <header>
        <div class="top-row">
            <div style="display: flex; align-items: center; gap: 15px;">
                <h1>The Prism Engine</h1>
                <select id="ticker-select">
                    {"".join([f'<option value="{t}">{t}</option>' for t in ticker_payload.keys()])}
                </select>
            </div>
            <div class="stats">
                <div class="stat-box">Total Trades: <span id="trade-count">0</span></div>
                <div class="stat-box">Net PnL: <span id="net-pnl">0.00</span> INR</div>
            </div>
            <div class="controls">
                <label class="checkbox-container"><input type="checkbox" id="pause-on-trade" checked> Pause on Trade</label>
                <label class="checkbox-container">Speed: <input type="range" id="speed" min="1" max="100" value="40"></label>
                <button id="play-pause">Play Simulation</button>
            </div>
        </div>
        <div class="bottom-row">
            <span>Timeline: </span>
            <input type="range" id="timeline" min="50" max="100" value="50">
            <span id="timeline-date">Loading...</span>
        </div>
    </header>
    <div id="chart-container"></div>

    <script>
        const tickerPayload = {json.dumps(ticker_payload)};
        
        let currentTicker = "{first_ticker}";
        let chartData = tickerPayload[currentTicker].chart_data;
        let trades = tickerPayload[currentTicker].trades;
        let smaData = tickerPayload[currentTicker].sma_data;
        let bbUpperData = tickerPayload[currentTicker].bb_upper_data;
        let bbLowerData = tickerPayload[currentTicker].bb_lower_data;
        let activeTradesList = tickerPayload[currentTicker].active_trades;
        
        const chartOptions = {{
            layout: {{ textColor: '#cbd5e1', background: {{ type: 'solid', color: '#0f172a' }} }},
            grid: {{ vertLines: {{ color: '#1e293b' }}, horzLines: {{ color: '#1e293b' }} }},
            crosshair: {{ mode: LightweightCharts.CrosshairMode.Normal }},
            timeScale: {{ timeVisible: true, secondsVisible: false }},
        }};
        
        const container = document.getElementById('chart-container');
        const chart = LightweightCharts.createChart(container, chartOptions);
        
        const candlestickSeries = chart.addCandlestickSeries({{
            upColor: '#22c55e', downColor: '#ef4444', 
            borderVisible: false, wickUpColor: '#22c55e', wickDownColor: '#ef4444'
        }});
        
        const smaSeries = chart.addLineSeries({{ color: '#f59e0b', lineWidth: 1, title: 'SMA 20' }});
        const bbUpperSeries = chart.addLineSeries({{ color: '#38bdf8', lineWidth: 1, lineStyle: 2, title: 'BB Upper' }});
        const bbLowerSeries = chart.addLineSeries({{ color: '#38bdf8', lineWidth: 1, lineStyle: 2, title: 'BB Lower' }});
        
        let currentIndex = 50;
        let playing = false;
        let timer = null;
        
        const tradeZones = [];
        
        function initTradeZones() {{
            // Clear existing
            tradeZones.forEach(zone => {{
                chart.removeSeries(zone.tpSeries);
                chart.removeSeries(zone.slSeries);
            }});
            tradeZones.length = 0;
            
            activeTradesList.forEach(t => {{
                const isBuy = t.action === 'BUY';
                const tpColor = 'rgba(34, 197, 94, 0.15)';
                const slColor = 'rgba(239, 68, 68, 0.15)';
                
                const tpSeries = chart.addBaselineSeries({{
                    baseValue: {{ type: 'price', price: t.entry_price }},
                    topFillColor1: isBuy ? tpColor : 'transparent',
                    topFillColor2: isBuy ? tpColor : 'transparent',
                    bottomFillColor1: !isBuy ? tpColor : 'transparent',
                    bottomFillColor2: !isBuy ? tpColor : 'transparent',
                    topLineColor: isBuy ? 'rgba(34, 197, 94, 0.6)' : 'transparent',
                    bottomLineColor: !isBuy ? 'rgba(34, 197, 94, 0.6)' : 'transparent',
                    lineWidth: 1,
                    lineStyle: LightweightCharts.LineStyle.Dashed,
                    baseLineVisible: true,
                    baseLineColor: '#94a3b8',
                    baseLineWidth: 1,
                    baseLineStyle: LightweightCharts.LineStyle.Dashed
                }});
                
                const slSeries = chart.addBaselineSeries({{
                    baseValue: {{ type: 'price', price: t.entry_price }},
                    topFillColor1: !isBuy ? slColor : 'transparent',
                    topFillColor2: !isBuy ? slColor : 'transparent',
                    bottomFillColor1: isBuy ? slColor : 'transparent',
                    bottomFillColor2: isBuy ? slColor : 'transparent',
                    topLineColor: !isBuy ? 'rgba(239, 68, 68, 0.6)' : 'transparent',
                    bottomLineColor: isBuy ? 'rgba(239, 68, 68, 0.6)' : 'transparent',
                    lineWidth: 1,
                    lineStyle: LightweightCharts.LineStyle.Solid,
                    baseLineVisible: false
                }});
                
                tradeZones.push({{ tpSeries, slSeries, t }});
            }});
        }}
        
        function formatTime(unixTS) {{
            const d = new Date(unixTS * 1000);
            return d.toLocaleString();
        }}

        function renderStateUpToIndex(index) {{
            if (chartData.length === 0) return;
            candlestickSeries.setData(chartData.slice(0, index));
            const lastTime = chartData[index-1].time;
            
            smaSeries.setData(smaData.filter(d => d.time <= lastTime));
            bbUpperSeries.setData(bbUpperData.filter(d => d.time <= lastTime));
            bbLowerSeries.setData(bbLowerData.filter(d => d.time <= lastTime));
            
            document.getElementById('timeline-date').innerText = formatTime(lastTime);
            
            let runningPnl = 0;
            let tradeCount = 0;
            let currentMarkers = [];
            
            const pastTrades = trades.filter(t => t.time <= lastTime);
            pastTrades.forEach(t => {{
                currentMarkers.push(t);
                if (t.action === 'SELL' || t.action === 'COVER') {{
                    tradeCount++;
                }}
                runningPnl += t.pnl;
            }});
            candlestickSeries.setMarkers(currentMarkers);
            
            // Draw Box Zones for Trades
            tradeZones.forEach(zone => {{
                if (zone.t.time1 <= lastTime) {{
                    let end_time = zone.t.time2;
                    if (lastTime < zone.t.time2) end_time = lastTime;
                    
                    if (zone.t.tp_path && zone.t.sl_path) {{
                        const tpData = zone.t.tp_path.filter(d => d.time <= end_time);
                        const slData = zone.t.sl_path.filter(d => d.time <= end_time);
                        zone.tpSeries.setData(tpData);
                        zone.slSeries.setData(slData);
                    }} else {{
                        const times = chartData.filter(d => d.time >= zone.t.time1 && d.time <= end_time).map(d => d.time);
                        if (times.length > 0) {{
                            const tpData = times.map(time => ({{ time: time, value: zone.t.tp_price }}));
                            const slData = times.map(time => ({{ time: time, value: zone.t.sl_price }}));
                            zone.tpSeries.setData(tpData);
                            zone.slSeries.setData(slData);
                        }}
                    }}
                }} else {{
                    zone.tpSeries.setData([]);
                    zone.slSeries.setData([]);
                }}
            }});
            
            document.getElementById('trade-count').innerText = tradeCount;
            const pnlEl = document.getElementById('net-pnl');
            pnlEl.innerText = runningPnl.toFixed(2);
            pnlEl.className = runningPnl >= 0 ? 'positive' : 'negative';
        }}
        
        function nextFrame() {{
            if (currentIndex >= chartData.length) {{
                playing = false;
                document.getElementById('play-pause').innerText = 'Simulation Finished';
                clearInterval(timer);
                return;
            }}
            
            currentIndex++;
            document.getElementById('timeline').value = currentIndex;
            renderStateUpToIndex(currentIndex);
            chart.timeScale().scrollToRealTime();
            
            const lastTime = chartData[currentIndex-1].time;
            const tradesAtTime = trades.filter(t => t.time === lastTime);
            if (tradesAtTime.length > 0 && document.getElementById('pause-on-trade').checked) {{
                playing = false;
                document.getElementById('play-pause').innerText = 'Play Simulation';
                document.getElementById('play-pause').style.background = '#3b82f6';
                clearInterval(timer);
            }}
        }}
        
        function loadTicker(ticker) {{
            if (playing) {{
                playing = false;
                clearInterval(timer);
                document.getElementById('play-pause').innerText = 'Play Simulation';
                document.getElementById('play-pause').style.background = '#3b82f6';
            }}
            
            currentTicker = ticker;
            chartData = tickerPayload[currentTicker].chart_data;
            trades = tickerPayload[currentTicker].trades;
            smaData = tickerPayload[currentTicker].sma_data;
            bbUpperData = tickerPayload[currentTicker].bb_upper_data;
            bbLowerData = tickerPayload[currentTicker].bb_lower_data;
            activeTradesList = tickerPayload[currentTicker].active_trades;
            
            currentIndex = 50;
            const timelineEl = document.getElementById('timeline');
            timelineEl.max = chartData.length;
            timelineEl.value = 50;
            
            initTradeZones();
            renderStateUpToIndex(currentIndex);
            chart.timeScale().fitContent();
        }}
        
        document.getElementById('ticker-select').addEventListener('change', (e) => {{
            loadTicker(e.target.value);
        }});
        
        document.getElementById('play-pause').addEventListener('click', (e) => {{
            playing = !playing;
            if (playing) {{
                if (currentIndex >= chartData.length - 1) currentIndex = 50;
                e.target.innerText = 'Pause';
                e.target.style.background = '#ef4444';
                const speed = 101 - document.getElementById('speed').value;
                timer = setInterval(nextFrame, speed);
            }} else {{
                e.target.innerText = 'Play Simulation';
                e.target.style.background = '#3b82f6';
                clearInterval(timer);
            }}
        }});
        
        document.getElementById('speed').addEventListener('input', (e) => {{
            if (playing) {{
                clearInterval(timer);
                const speed = 101 - e.target.value;
                timer = setInterval(nextFrame, speed);
            }}
        }});
        
        document.getElementById('timeline').addEventListener('input', (e) => {{
            currentIndex = parseInt(e.target.value);
            renderStateUpToIndex(currentIndex);
        }});
        
        window.addEventListener('resize', () => {{
            chart.applyOptions({{ width: container.clientWidth, height: container.clientHeight }});
        }});
        
        // Initial setup
        loadTicker(currentTicker);
    </script>
</body>
</html>
"""

    out_path = os.path.join(script_dir, "..", "replay.html")
    with open(out_path, "w", encoding='utf-8') as f:
        f.write(html_content)
        
    print(f"Success! Generated Live Replay UI at: {os.path.abspath(out_path)}")

if __name__ == "__main__":
    main()
