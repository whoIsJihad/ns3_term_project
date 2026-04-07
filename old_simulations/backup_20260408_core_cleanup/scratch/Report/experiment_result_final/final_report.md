# Final Experiment Report

## 1) Network Topologies Used
- Wired topology: scalable Topology-3 style aggregation.
  Sources connect to an aggregation router, then a core router, then one destination over a bottleneck link.
- Wireless topology: WiFi 802.11g ad-hoc mobile network using AODV and random waypoint mobility.
  Single bottleneck mode is enabled so hotspot sender/receiver stress queue behavior.

## 2) Parameter Variation Summary
| Parameter | Values | Applies To |
|---|---|---|
| Nodes | 20, 40, 60, 80, 100 | Wired + Wireless |
| Flows | 10, 20, 30, 40, 50 | Wired + Wireless |
| Traffic Rate (packets/s) | 100, 200, 300, 400, 500 | Wired + Wireless |
| Node Speed (m/s) | 5, 10, 15, 20, 25 | Wireless only |

## 3) Modifications Made in the Simulator
- Added a unified wired simulation file with one coherent Topology-3 design and scalable node/flow/rate inputs.
- Standardized wireless output format to the same CSV_RESULT schema used by wired runs.
- Added wireless energy-consumption extraction from BasicEnergySource remaining energy.
- Implemented a single Python orchestrator that collects all runs into one CSV and generates all plots.

## 4) Results Execution Summary
- Total runs attempted: 145
- Successful runs: 145
- Failed runs: 0

## 5) Discussion
### Throughput and Delay vs Node Density
- Wired throughput with node increase: increased by 0.18% (9.572 -> 9.589).
- Wireless throughput with node increase: decreased by 25.92% (1.398 -> 1.036).
- Wired delay with node increase: decreased by 0.09% (136.638 -> 136.511).
- Wireless delay with node increase: increased by 20.61% (419.085 -> 505.440).

### Impact of Mobility Speed (Wireless)
- Throughput vs speed: decreased by 92.89% (3.814 -> 0.271).
- Delay vs speed: increased by 0.95% (496.551 -> 501.286).
- Energy vs speed: decreased by 1.22% (1023.544 -> 1011.019).

## 6) Generated Plot Files
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/Throughput_Mbps_vs_nNodes.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/Delay_ms_vs_nNodes.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/PDR_pct_vs_nNodes.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/DropRatio_pct_vs_nNodes.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/EnergyConsumed_J_vs_nNodes.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/Throughput_Mbps_vs_nFlows.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/Delay_ms_vs_nFlows.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/PDR_pct_vs_nFlows.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/DropRatio_pct_vs_nFlows.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/EnergyConsumed_J_vs_nFlows.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/Throughput_Mbps_vs_packetsPerSecond.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/Delay_ms_vs_packetsPerSecond.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/PDR_pct_vs_packetsPerSecond.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/DropRatio_pct_vs_packetsPerSecond.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/EnergyConsumed_J_vs_packetsPerSecond.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/Throughput_Mbps_vs_nodeSpeed.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/Delay_ms_vs_nodeSpeed.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/PDR_pct_vs_nodeSpeed.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/DropRatio_pct_vs_nodeSpeed.png
- /home/jihad/ns-allinone-3.43/ns-3.43/experiment_result_final/plots/EnergyConsumed_J_vs_nodeSpeed.png