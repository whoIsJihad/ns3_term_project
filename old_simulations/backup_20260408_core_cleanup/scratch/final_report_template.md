# Final Experiment Report

## 1) Network Topologies Used
- Wired: Topology-3 style aggregation.
  Multiple source hosts connect to an aggregation router, then a core router, then one bottleneck link to the destination host.
- Wireless 802.11 Mobile: Ad-hoc WiFi with AODV and random waypoint mobility.
  Queue discipline is applied in single-bottleneck mode to stress queue behavior.

## 2) Parameter Variation Summary
| Parameter | Values | Applies To |
|---|---|---|
| Nodes | 20, 40, 60, 80, 100 | Wired + Wireless |
| Flows | 10, 20, 30, 40, 50 | Wired + Wireless |
| Traffic Rate (packets/s) | 100, 200, 300, 400, 500 | Wired + Wireless |
| Speed (m/s) | 5, 10, 15, 20, 25 | Wireless only |

## 3) Required Metrics
- Network Throughput (Mbps)
- End-to-End Delay (ms)
- Packet Delivery Ratio (PDR, %)
- Packet Drop Ratio (%)
- Energy Consumption (J, Wireless only)

## 4) Modifications Made in the Simulator
- Added unified wired topology implementation with scalable host/flow/rate inputs.
- Standardized wireless CSV_RESULT output to match wired parser schema.
- Added wireless node energy-consumption calculation from BasicEnergySource remaining energy.
- Added single Python orchestrator for run/collect/plot/report.

## 5) Results and Plots
Insert generated plots from experiment_result_final/plots:
- Throughput vs Nodes / Flows / Traffic Rate / Speed
- Delay vs Nodes / Flows / Traffic Rate / Speed
- PDR vs Nodes / Flows / Traffic Rate / Speed
- Drop Ratio vs Nodes / Flows / Traffic Rate / Speed
- Energy vs Nodes / Flows / Traffic Rate / Speed (wireless-only where appropriate)

## 6) Discussion
- Throughput and delay trend as node density increases.
- Throughput and delay trend as speed increases in wireless.
- Trade-offs between wired and wireless behavior.
- AQM-specific observations (queue stability, drop behavior, and fairness implications).

## 7) Conclusion
- Summary of best-performing configuration(s).
- Practical implications for your final submission choice.
