import os
import csv

def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    output_path = os.path.join(script_dir, "..", "data", "ai_signals.csv")
    
    # Fake News Events and the Agent's decision
    signals = [
        # RELIANCE.NS Signals
        {"Datetime": "2024-10-14 15:15:00+05:30", "Ticker": "RELIANCE.NS", "Action": "SHORT"},
        {"Datetime": "2024-08-28 15:15:00+05:30", "Ticker": "RELIANCE.NS", "Action": "BUY"},
        {"Datetime": "2026-01-05 15:15:00+05:30", "Ticker": "RELIANCE.NS", "Action": "SHORT"},

        # TCS.NS Signals
        {"Datetime": "2024-04-12 15:15:00+05:30", "Ticker": "TCS.NS", "Action": "BUY"},
        {"Datetime": "2024-07-11 14:15:00+05:30", "Ticker": "TCS.NS", "Action": "BUY"},
        {"Datetime": "2024-01-11 15:15:00+05:30", "Ticker": "TCS.NS", "Action": "SHORT"},

        # INFY.NS Signals
        {"Datetime": "2024-10-16 15:15:00+05:30", "Ticker": "INFY.NS", "Action": "SHORT"},
        {"Datetime": "2024-01-11 15:15:00+05:30", "Ticker": "INFY.NS", "Action": "SHORT"},
        {"Datetime": "2024-04-18 15:15:00+05:30", "Ticker": "INFY.NS", "Action": "SHORT"},
    ]
    
    print("--- [Python AI Agent: Phase 3 Mock] ---")
    print("Agent is reading the global news feed...")
    print("Agent detected 9 major macroeconomic events for RELIANCE.NS, TCS.NS, and INFY.NS.")
    print(f"Exporting strict execution signals to {output_path}...")
    
    with open(output_path, mode='w', newline='') as file:
        writer = csv.DictWriter(file, fieldnames=["Datetime", "Ticker", "Action"])
        writer.writeheader()
        writer.writerows(signals)
        
    print("AI Engine has handed off execution to the C++ Physics Engine.")

if __name__ == "__main__":
    main()
