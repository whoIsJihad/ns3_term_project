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
- Total runs attempted: 175
- Successful runs: 175
- Failed runs: 0

## 5) Discussion
### Throughput and Delay vs Node Density
- Wired throughput with node increase: increased by 0.08% (9.608 -> 9.616).
- Wireless throughput with node increase: decreased by 14.06% (1.445 -> 1.242).
- Wired delay with node increase: increased by 0.14% (123.719 -> 123.898).
- Wireless delay with node increase: increased by 16.74% (432.573 -> 505.003).

### Impact of Mobility Speed (Wireless)
- Throughput vs speed: decreased by 88.48% (3.644 -> 0.420).
- Delay vs speed: decreased by 14.32% (497.634 -> 426.349).
- Energy vs speed: decreased by 1.33% (1023.751 -> 1010.125).

## 6) Generated Plot Files
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/Throughput_Mbps_vs_nNodes.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/Delay_ms_vs_nNodes.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/PDR_pct_vs_nNodes.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/DropRatio_pct_vs_nNodes.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/EnergyConsumed_J_vs_nNodes.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/Throughput_Mbps_vs_nFlows.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/Delay_ms_vs_nFlows.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/PDR_pct_vs_nFlows.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/DropRatio_pct_vs_nFlows.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/EnergyConsumed_J_vs_nFlows.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/Throughput_Mbps_vs_packetsPerSecond.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/Delay_ms_vs_packetsPerSecond.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/PDR_pct_vs_packetsPerSecond.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/DropRatio_pct_vs_packetsPerSecond.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/EnergyConsumed_J_vs_packetsPerSecond.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/Throughput_Mbps_vs_nodeSpeed.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/Delay_ms_vs_nodeSpeed.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/PDR_pct_vs_nodeSpeed.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/DropRatio_pct_vs_nodeSpeed.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/EnergyConsumed_J_vs_nodeSpeed.png
- /home/jihad/ns-allinone-3.43/ns-3.43/report stuff/run_20260407_113247/plots/strict_slice_metadata.csv