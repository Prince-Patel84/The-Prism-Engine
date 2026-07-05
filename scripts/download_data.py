import yfinance as yf
import pandas as pd
import os

# 1. Read from Central Config
script_dir = os.path.dirname(os.path.abspath(__file__))
config_path = os.path.join(script_dir, "..", "config.txt")
config = {}
with open(config_path, "r") as f:
    for line in f:
        if "=" in line:
            key, val = line.strip().split("=", 1)
            config[key] = val

TICKERS_STR = config.get("TICKERS", "RELIANCE.NS")
PERIOD = config.get("PERIOD", "730d")
INTERVAL = config.get("INTERVAL", "1h")
DOWNLOAD_DATA = config.get("DOWNLOAD_DATA", "true").lower() == "true"

if not DOWNLOAD_DATA:
    print("Skipping download as DOWNLOAD_DATA is false in config.txt.")
    exit(0)

# ==========================================
# 🚀 DOWNLOADER SCRIPT
# ==========================================
tickers_list = [t.strip() for t in TICKERS_STR.split(",") if t.strip()]

script_dir = os.path.dirname(os.path.abspath(__file__))
data_dir = os.path.join(script_dir, "..", "data")
os.makedirs(data_dir, exist_ok=True)

for ticker in tickers_list:
    print(f"Downloading {ticker} data for {PERIOD} at {INTERVAL} intervals...")

    # 1. Fetch the data from Yahoo Finance
    data = yf.download(tickers=ticker, period=PERIOD, interval=INTERVAL)

    if data.empty:
        print(f"Error: No data found for {ticker}! Skipping...")
        continue

    # 2. Clean up the CSV format for our C++ Robot
    if isinstance(data.columns, pd.MultiIndex):
        data.columns = data.columns.get_level_values(0)

    data = data.dropna()
    if 'Volume' in data.columns:
        data = data[data['Volume'] > 0]
        
    data = data.reset_index()
    
    # 2.5 Ensure columns are ordered exactly: Datetime, Open, High, Low, Close, Volume
    # Datetime index name could be 'Datetime' or 'Date' depending on frequency
    dt_col = 'Datetime' if 'Datetime' in data.columns else 'Date'
    data = data[[dt_col, 'Open', 'High', 'Low', 'Close', 'Volume']]

    # 3. Save the file!
    filename = os.path.join(data_dir, f"{ticker}_{INTERVAL}.csv")
    data.to_csv(filename, index=False)

    print(f"Success! Data saved to: {filename}")
    print(f"Rows downloaded for {ticker}: {len(data)}\n")
