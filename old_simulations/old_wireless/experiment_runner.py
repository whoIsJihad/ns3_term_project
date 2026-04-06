import subprocess
import csv
import os

try:
    import pandas as pd
    import matplotlib.pyplot as plt
    import seaborn as sns
except ImportError:
    print("Warning: Pandas, Matplotlib, or Seaborn not found. Visualizations will be skipped.")
    print("Run: pip install pandas matplotlib seaborn")
    pd = None

# Results Directory
RESULTS_DIR = os.path.join(os.getcwd(), "experiment_results")
os.makedirs(RESULTS_DIR, exist_ok=True)

WIFI_CSV = os.path.join(RESULTS_DIR, 'wifi_mobile_results.csv')
WPAN_CSV = os.path.join(RESULTS_DIR, 'wpan_static_results.csv')

# Variations (Reduced slightly for quicker testing, but feel free to expand)
nodes_list = [20, 40, 60, 80, 100]
flows_list = [10, 20, 30] 
pps_list = [100, 300, 500]
speed_list = [5, 15, 25]
coverage_list = [1, 3, 5]

def run_sim(command):
    print(f"Running: {' '.join(command)}")
    result = subprocess.run(command, capture_output=True, text=True)
    out_lines = result.stdout.strip().split('\n')
    if len(out_lines) > 0:
        return out_lines[-1] # Assuming the final echo is the CSV line
    return ""

def visualize_data():
    if pd is None:
        return
        
    print(f"Generating visualizations in {RESULTS_DIR}...")
    sns.set_theme(style="whitegrid")

    # --- WiFi Visualization ---
    if os.path.exists(WIFI_CSV):
        df_wifi = pd.read_csv(WIFI_CSV)
        if not df_wifi.empty:
            plt.figure(figsize=(10, 6))
            sns.lineplot(data=df_wifi, x='nNodes', y='Throughput_Mbps', hue='nodeSpeed', marker='o')
            plt.title('WiFi 802.11: Throughput vs Number of Nodes (by Node Speed)')
            plt.savefig(os.path.join(RESULTS_DIR, 'wifi_throughput_vs_nodes.png'))
            plt.close()

            plt.figure(figsize=(10, 6))
            sns.lineplot(data=df_wifi, x='nNodes', y='Delay_ms', hue='nFlows', marker='o')
            plt.title('WiFi 802.11: Delay vs Number of Nodes (by Active Flows)')
            plt.savefig(os.path.join(RESULTS_DIR, 'wifi_delay_vs_nodes.png'))
            plt.close()

    # --- WPAN Visualization ---
    if os.path.exists(WPAN_CSV):
        df_wpan = pd.read_csv(WPAN_CSV)
        if not df_wpan.empty:
            plt.figure(figsize=(10, 6))
            sns.lineplot(data=df_wpan, x='nNodes', y='PDR', hue='txRangeMultiplier', marker='o')
            plt.title('WPAN 802.15.4: Packet Delivery Ratio vs Nodes')
            plt.ylabel('Packet Delivery Ratio (%)')
            plt.savefig(os.path.join(RESULTS_DIR, 'wpan_pdr_vs_nodes.png'))
            plt.close()

            plt.figure(figsize=(10, 6))
            sns.lineplot(data=df_wpan, x='nNodes', y='DropRatio', hue='packetsPerSecond', marker='o')
            plt.title('WPAN 802.15.4: Drop Ratio vs Nodes')
            plt.ylabel('Drop Ratio (%)')
            plt.savefig(os.path.join(RESULTS_DIR, 'wpan_dropratio_vs_nodes.png'))
            plt.close()

    print("Visualizations complete!")

def main():
    # 1. 802.11 Mobile Sim
    print(f"Saving WiFi results to {WIFI_CSV}")
    with open(WIFI_CSV, 'w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(['nNodes', 'nFlows', 'packetsPerSecond', 'nodeSpeed', 'Throughput_Mbps', 'Delay_ms', 'PDR', 'DropRatio'])
        
        for n in nodes_list:
            for fl in flows_list:
                for pps in pps_list:
                    for spd in speed_list:
                        cmd = [
                            './ns3', 'run', 
                            f'wifi-mobile-sim --nNodes={n} --nFlows={fl} --packetsPerSecond={pps} --nodeSpeed={spd}'
                        ]
                        res = run_sim(cmd)
                        if res and len(res.split(',')) == 8:
                            writer.writerow(res.split(','))

    # 2. 802.15.4 Static Sim
    print(f"Saving WPAN results to {WPAN_CSV}")
    with open(WPAN_CSV, 'w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(['nNodes', 'nFlows', 'packetsPerSecond', 'txRangeMultiplier', 'Throughput_kbps', 'Delay_ms', 'PDR', 'DropRatio'])
        
        for n in nodes_list:
            for fl in flows_list:
                for pps in pps_list:
                    for cov in coverage_list:
                        cmd = [
                            './ns3', 'run', 
                            f'wpan-static-sim --nNodes={n} --nFlows={fl} --packetsPerSecond={pps} --txRangeMultiplier={cov}'
                        ]
                        res = run_sim(cmd)
                        if res and len(res.split(',')) == 8:
                            writer.writerow(res.split(','))

    # Generate Visualizations
    visualize_data()

if __name__ == '__main__':
    main()
