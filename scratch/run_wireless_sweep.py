import subprocess
import csv
import os

try:
    import pandas as pd
    import matplotlib.pyplot as plt
    import seaborn as sns
except ImportError:
    print("Warning: Pandas, Matplotlib, or Seaborn not found. Visualizations will be skipped.")
    pd = None

# Results Directory
RESULTS_DIR = os.path.join(os.getcwd(), "experiment_results_wireless")
os.makedirs(RESULTS_DIR, exist_ok=True)

WIFI_CSV = os.path.join(RESULTS_DIR, 'wifi_mobile_results_all_algos.csv')
WPAN_CSV = os.path.join(RESULTS_DIR, 'wpan_static_results_all_algos.csv')

# Variations (chosen to exercise queue behavior and expose AQM differences)
algorithms = ['hybrid', 'red', 'codel', 'pie', 'droptail']
nodes_list = [10, 20]
flows_list = [8]
pps_list = [120, 180, 240, 300]
speed_list = [0]

PACKET_SIZE = 1024
QUEUE_SIZE_PACKETS = 20
AREA_SIZE = 80
MAX_RANGE_FACTOR = 3.0
PAUSE_TIME = 0
APP_START_TIME = 5
APP_STOP_TIME = 15
SIM_STOP_TIME = 20
SINGLE_BOTTLENECK = 1
HOTSPOT_NODE = 0
BOTTLENECK_RECEIVER = 1


def _extract_csv_line(stdout_text):
    lines = [line.strip() for line in stdout_text.splitlines() if line.strip()]
    for line in reversed(lines):
        parts = line.split(',')
        if len(parts) == 9 and parts[0] in algorithms:
            return line
    return ""


def run_sim(command, expected_algo):
    print(f"Running: {' '.join(command)}")
    result = subprocess.run(command, capture_output=True, text=True, timeout=900)

    if result.returncode != 0:
        print("  ERROR: simulation command failed")
        if result.stdout.strip():
            print(f"  stdout: {result.stdout.strip().splitlines()[-1]}")
        if result.stderr.strip():
            print(f"  stderr: {result.stderr.strip().splitlines()[-1]}")
        return ""

    csv_line = _extract_csv_line(result.stdout)
    if not csv_line:
        print("  WARNING: no valid CSV output line found")
        stdout_lines = [line for line in result.stdout.splitlines() if line.strip()]
        stderr_lines = [line for line in result.stderr.splitlines() if line.strip()]
        if stdout_lines:
            print("  stdout tail:")
            for line in stdout_lines[-3:]:
                print(f"    {line}")
        if stderr_lines:
            print("  stderr tail:")
            for line in stderr_lines[-3:]:
                print(f"    {line}")
        return ""

    algo_name = csv_line.split(',')[0]
    if algo_name != expected_algo:
        print(f"  WARNING: expected algo={expected_algo}, but output was {algo_name}; skipping row")
        return ""
    return csv_line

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
            sns.lineplot(data=df_wifi, x='nNodes', y='Delay_ms', hue='Algorithm', marker='o')
            plt.title('WiFi 802.11: Delay vs Nodes (AQM Comparison)')
            plt.savefig(os.path.join(RESULTS_DIR, 'wifi_delay_comparison.png'))
            plt.close()

            plt.figure(figsize=(10, 6))
            sns.lineplot(data=df_wifi, x='nNodes', y='Throughput_Mbps', hue='Algorithm', marker='o')
            plt.title('WiFi 802.11: Throughput vs Nodes (AQM Comparison)')
            plt.savefig(os.path.join(RESULTS_DIR, 'wifi_throughput_comparison.png'))
            plt.close()

    # --- WPAN Visualization ---
    if os.path.exists(WPAN_CSV):
        df_wpan = pd.read_csv(WPAN_CSV)
        if not df_wpan.empty:
            plt.figure(figsize=(10, 6))
            sns.lineplot(data=df_wpan, x='nNodes', y='PDR', hue='Algorithm', marker='o')
            plt.title('WPAN 802.15.4: Packet Delivery Ratio vs Nodes (AQM)')
            plt.ylabel('Packet Delivery Ratio (%)')
            plt.savefig(os.path.join(RESULTS_DIR, 'wpan_pdr_comparison.png'))
            plt.close()

    print("Visualizations complete!")

def main():
    print(f"Saving WiFi results to {WIFI_CSV}")
    with open(WIFI_CSV, 'w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(['Algorithm', 'nNodes', 'nFlows', 'packetsPerSecond', 'nodeSpeed', 'Throughput_Mbps', 'Delay_ms', 'PDR', 'DropRatio'])
        
        for algo in algorithms:
            for n in nodes_list:
                for fl in flows_list:
                    for pps in pps_list:
                        for spd in speed_list:
                            cmd = [
                                './ns3', 'run', 
                                f'wifi_{algo} --nNodes={n} --nFlows={fl} --packetsPerSecond={pps} '
                                f'--packetSize={PACKET_SIZE} --queueSizePackets={QUEUE_SIZE_PACKETS} '
                                f'--singleBottleneck={SINGLE_BOTTLENECK} --hotspotNode={HOTSPOT_NODE} '
                                f'--bottleneckReceiver={BOTTLENECK_RECEIVER} '
                                f'--nodeSpeed={spd} --pauseTime={PAUSE_TIME} --areaSize={AREA_SIZE} '
                                f'--maxRangeFactor={MAX_RANGE_FACTOR} --appStartTime={APP_START_TIME} '
                                f'--appStopTime={APP_STOP_TIME} --simStopTime={SIM_STOP_TIME}'
                            ]
                            res = run_sim(cmd, expected_algo=algo)
                            if res and len(res.split(',')) == 9:
                                writer.writerow(res.split(','))
                            else:
                                print(f"  WARNING: skipping invalid row for algo={algo}, n={n}, flows={fl}, pps={pps}, speed={spd}")

    # print(f"Saving WPAN results to {WPAN_CSV}")
    # with open(WPAN_CSV, 'w', newline='') as f:
    #     writer = csv.writer(f)
    #     writer.writerow(['Algorithm', 'nNodes', 'nFlows', 'packetsPerSecond', 'txRangeMultiplier', 'Throughput_kbps', 'Delay_ms', 'PDR', 'DropRatio'])
        
    #     for algo in algorithms:
    #         for n in nodes_list:
    #             for fl in flows_list:
    #                 for pps in pps_list:
    #                     for cov in coverage_list:
    #                         cmd = [
    #                             './ns3', 'run', 
    #                             f'wpan_{algo} --nNodes={n} --nFlows={fl} --packetsPerSecond={pps} --txRangeMultiplier={cov}'
    #                         ]
    #                         res = run_sim(cmd)
    #                         if res and len(res.split(',')) == 9:
    #                             writer.writerow(res.split(','))

    visualize_data()

if __name__ == '__main__':
    main()
