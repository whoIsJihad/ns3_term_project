---
title: "NS-3 Hybrid AQM Performance Analysis"
subtitle: "Comprehensive Simulation Results and Comparative Evaluation"
author: "Rabiul Awal Jihad"
date: "April 7, 2026"
geometry: margin=1.2in
fontsize: 12pt
colorlinks: true
...
Exact wired topology averages by algorithm:

| Algorithm | Throughput (Mbps) | Delay (ms) | PDR (%) | Drop Ratio (%) |
|---|---:|---:|---:|---:|
| Drop-Tail | 10.1607 | 232.4873 | 16.6650 | 83.3350 |
| RED | 10.1606 | 233.0936 | 16.6648 | 83.3352 |
| CoDel | 10.1074 | 198.0349 | 16.5763 | 83.4237 |
| PI | 10.0792 | 163.4789 | 16.5228 | 83.4772 |
| Hybrid | 7.7947 | 173.4044 | 12.6113 | 87.3887 |

Detailed interpretation:

- Throughput cluster of RED/Drop-Tail/CoDel/PI around ~10 Mbps confirms bottleneck saturation in wired runs.
- Hybrid is the only clear throughput outlier in wired (7.7947 Mbps), showing stronger early-drop behavior under current tuning.
- On delay, PI is best in wired (163.4789 ms), with Hybrid second (173.4044 ms), indicating Hybrid still preserves delay control compared to RED/Drop-Tail.
- Reliability cost is visible for Hybrid: lower PDR and higher drop ratio than all wired baselines.
 - CoDel and RED are strongest for reliability-focused metrics.
 - Hybrid AQM v2 provides the lowest wireless energy consumption, but lower throughput/PDR than CoDel and RED in this dataset.
</div>
Exact wired sweep endpoints and impact:

| Sweep | Metric | First Point | Last Point | Relative Change |
|---|---|---:|---:|---:|
| nNodes (20 to 100) | Throughput (Mbps) | 9.6082 | 9.6161 | +0.08% |
| nNodes (20 to 100) | Delay (ms) | 123.7188 | 123.8978 | +0.14% |
| nNodes (20 to 100) | PDR (%) | 12.6851 | 12.6956 | +0.08% |
| nNodes (20 to 100) | Drop Ratio (%) | 87.3149 | 87.3044 | -0.01% |
| nFlows (10 to 50) | Throughput (Mbps) | 9.5044 | 9.7042 | +2.10% |
| nFlows (10 to 50) | Delay (ms) | 67.6234 | 460.5137 | +581.00% |
| nFlows (10 to 50) | PDR (%) | 37.6440 | 7.6871 | -79.58% |
| nFlows (10 to 50) | Drop Ratio (%) | 62.3560 | 92.3129 | +48.04% |
| packetsPerSecond (100 to 500) | Throughput (Mbps) | 9.4258 | 9.9910 | +6.00% |
| packetsPerSecond (100 to 500) | Delay (ms) | 68.4625 | 559.0530 | +716.49% |
| packetsPerSecond (100 to 500) | PDR (%) | 37.3700 | 7.9158 | -78.82% |
| packetsPerSecond (100 to 500) | Drop Ratio (%) | 62.6300 | 92.0842 | +47.03% |

Detailed interpretation:

- Node scaling has negligible wired impact in this setup because the bottleneck link is fixed and dominates behavior.
- Flow count and offered load are the primary wired stressors: they sharply increase queueing delay and reduce delivery ratio.
- Wired throughput can still rise slightly with offered load because low-load points underfill the bottleneck.
- The major tradeoff in wired runs is not "can we fill the link" but "how much delay and loss do we pay while filling it".
- Purpose: Evaluate AQM behavior in stable, predictable wired paths.
- Stress mechanism: Shared bottleneck queue under varying nodes, flows, and offered load.

#### Wireless Topology (802.11g Ad-hoc Mobile)
- Standard: IEEE 802.11g in ad-hoc mode.
- Routing: AODV.
- Mobility: Random waypoint with variable node speed.
- Stress mechanism: Single-bottleneck hotspot mode and path changes from mobility.
Exact aggregate and Hybrid mobility values:

| Node Speed (m/s) | Aggregate Throughput (Mbps) | Hybrid Throughput (Mbps) | Aggregate Delay (ms) | Hybrid Delay (ms) | Aggregate Energy (J) | Hybrid Energy (J) |
|---:|---:|---:|---:|---:|---:|---:|
| 5 | 3.6440 | 3.4186 | 497.6337 | 433.9013 | 1023.7507 | 1020.4598 |
| 10 | 1.0331 | 0.9502 | 421.9479 | 381.4197 | 1019.6233 | 1001.9366 |
| 15 | 0.1368 | 0.0017 | 452.8643 | 640.2750 | 1008.4015 | 1006.3277 |
| 20 | 0.0975 | 0.0522 | 326.6275 | 519.4908 | 1016.0773 | 1013.5923 |
| 25 | 0.4196 | 0.6943 | 426.3485 | 418.0299 | 1010.1248 | 1008.4662 |

Detailed interpretation:

- Throughput is the most mobility-sensitive metric by far (3.6440 to 0.4196 Mbps aggregate, -88.48%).
- Hybrid wireless has severe instability around 15-20 m/s (near-outage throughput at 15 m/s and high delay at both 15 and 20 m/s).
- Mobility trends are non-monotonic because route churn, MAC contention, and seed-specific geometry interact; higher speed does not always mean worse delay or energy.
- Energy changes are comparatively small, so the dominant mobility damage appears in delivery and delay, not total joules.

#### 1.2.3 Traffic Rate (100-500 packets/s)
- Purpose: Load sensitivity from light load to overload.
- Values: 100, 200, 300, 400, 500.
- Expected impact: Transition from underutilized to saturated queues.
| Throughput | 10.1607 Mbps (Drop-Tail) | 0.6770 Mbps (RED) | Wireless is 93.34% lower |
| Delay | 163.4789 ms (PI) | 363.6808 ms (CoDel) | Wireless is 122.47% higher |
| PDR | 16.6650% (Drop-Tail) | 0.9258% (CoDel) | Wireless is 94.44% lower |
- Values: 5, 10, 15, 20, 25.
- Expected impact: Route changes, variable contention, retransmission effects.
Detailed interpretation:

- Topology dominates algorithm choice for this dataset: moving from wired to wireless causes order-of-magnitude reliability and throughput loss.
- Even the best wireless throughput (0.6770 Mbps) is far below wired best (10.1607 Mbps), so optimization headroom in wireless is constrained by medium dynamics.
- Delay inflation from wired best to wireless best confirms queueing is not the only problem; retransmissions, contention, and path changes dominate.
- This is why Hybrid can still be best in energy but weak in throughput/PDR: topology stress overwhelms pure queue-controller improvements.
| Algorithm | Type | Mechanism |
|---|---|---|
| Drop-Tail | Baseline | FIFO, drop only when full |
| RED | Probabilistic | Early random drop from average queue |
| PI | Control-theoretic | PI feedback on queue state |
| CoDel | Delay-based | Controls sojourn time with target/interval logic |
| Hybrid AQM v2 | Hybrid controller | PI + delay safety + queue backstop |

Exact overall means (all completed runs):

| Algorithm | Throughput (Mbps, higher better) | Delay (ms, lower better) | PDR (% , higher better) | Wireless Energy (J, lower better) |
|---|---:|---:|---:|---:|
| RED | 4.7414 | 340.7261 | 7.6537 | 1014.7203 |
| CoDel | 4.7113 | 292.6897 | 7.6347 | 1012.4681 |
| Drop-Tail | 4.7000 | 328.3129 | 7.6149 | 1013.9686 |
| PI | 4.6641 | 332.2667 | 7.5505 | 1015.0433 |
| Hybrid | 3.6747 | 292.7079 | 5.8717 | 1008.1858 |

Metric-wise ranking summary:

- Throughput leader: RED.
- Delay leader: CoDel (Hybrid is statistically very close in mean delay).
- Reliability leader (PDR): RED.
- Energy leader (wireless): Hybrid.

Detailed interpretation:

- No single algorithm dominates all objectives.
- RED/CoDel dominate delivery-oriented metrics, while Hybrid dominates wireless energy.
- Hybrid’s delay competitiveness shows the control objective works, but delivery efficiency remains the main weakness in this tuning.
  - For flow sweep, that means 10 rows per algorithm (5 flow values x 2 topologies).
- Important edge case: if a run delivers zero packets (PDR = 0), delay can appear as 0 ms in the CSV because no successful packet exists to measure end-to-end latency. Those points indicate outage, not "excellent delay".

#### Design breakdown from implementation (exact controller settings used in this run)

- The aggregate line mixes two very different regimes (wired and wireless), so variance is high.
- In this run, the aggregate PDR flow-sweep coefficient of variation is about 101% to 104%, so point-to-point wiggles are expected.
- Wireless mobility and contention are stochastic; with one seed per point, local fluctuations remain visible.

Physical meaning of sweep trends:

- `nNodes` sweep: wireless contention/routing overhead usually increases with density; wired is less sensitive.
- `nFlows` sweep: more concurrent senders increase queue pressure, collisions, drops, and retransmissions.
- `packetsPerSecond` sweep: offered load pushes links from underloaded to saturated behavior.
- `nodeSpeed` sweep: route churn and MAC dynamics can improve or degrade metrics non-monotonically.

### 2.1 Throughput (Mbps)

Definition: Delivered goodput in Mbps.



#### 2.1.1 Throughput vs Number of Nodes

\imgwh{Report v2/run_20260407_113247/plots/Throughput_Mbps_vs_nNodes.png}{0.95\linewidth}{0.45\textheight}

Exact values used in this plot:

| nNodes | Wired mean throughput (Mbps) | Wireless mean throughput (Mbps) | Hybrid wired (Mbps) | Hybrid wireless (Mbps) |
|---:|---:|---:|---:|---:|
| 20 | 9.6082 | 1.4454 | 7.7747 | 1.1791 |
| 40 | 9.7368 | 0.1347 | 7.8791 | 0.0000 |
| 60 | 9.6151 | 0.1368 | 7.8067 | 0.0017 |
| 80 | 9.7658 | 3.0690 | 8.0213 | 3.2814 |
| 100 | 9.6161 | 1.2422 | 7.8109 | 1.3743 |

Detailed interpretation:

- Why Hybrid looks "good" in wired but weak in wireless:
  - Wired path is stable and bottleneck-limited around 10 Mbps, so control loops see predictable queues and fewer random losses.
  - Wireless path adds MAC contention, collisions, hidden-terminal style interference, and route churn; Hybrid safety/backstop then drops earlier, so goodput is reduced under stress.
- Why wireless oscillates instead of smoothly decreasing:
  - This sweep uses one random seed per point, so each nNodes value gets a different mobility/topology realization.
  - At n=40 and n=60, Hybrid wireless is almost outage-level (0.0000 and 0.0017 Mbps), while n=80 lands in a much better realization (3.2814 Mbps).
  - That jump is not a math error; it is run-to-run scenario sensitivity plus congestion-control interaction.
- Practical reading:
  - For this run, node-density trend in wireless is non-monotonic point-to-point, but reliability is generally fragile.
  - In wired, Hybrid is very stable (7.77-8.02 Mbps band), confirming deterministic bottleneck behavior.

\newpage

#### 2.1.2 Throughput vs Number of Flows

\imgwh{Report v2/run_20260407_113247/plots/Throughput_Mbps_vs_nFlows.png}{0.95\linewidth}{0.45\textheight}

Exact values used in this plot:

| nFlows | Wired mean throughput (Mbps) | Wireless mean throughput (Mbps) | Hybrid wired (Mbps) | Hybrid wireless (Mbps) |
|---:|---:|---:|---:|---:|
| 10 | 9.5044 | 0.1242 | 7.3918 | 0.1978 |
| 20 | 9.5372 | 0.1613 | 7.5559 | 0.1902 |
| 30 | 9.6151 | 0.1368 | 7.8067 | 0.0017 |
| 40 | 9.7794 | 0.2695 | 8.0213 | 0.0050 |
| 50 | 9.7042 | 0.1267 | 7.8993 | 0.2087 |

Detailed interpretation:

- Wired total throughput stays near link capacity as flows increase, so aggregate Mbps remains almost flat.
- But per-flow share drops with flow count because many senders divide similar aggregate capacity.
- Hybrid wireless values are extremely low and unstable (0.0017 to 0.2087 Mbps), indicating outage-prone operation for several flow points in this run.
- Oscillation mechanism is the same as 2.1.1: one seed per point plus route/contention randomness, amplified by aggressive queue control under hotspot stress.

\newpage
#### 2.1.3 Throughput vs Traffic Rate

\imgwh{Report v2/run_20260407_113247/plots/Throughput_Mbps_vs_packetsPerSecond.png}{0.95\linewidth}{0.45\textheight}

Exact values used in this plot:

| Traffic rate (pps) | Wired mean throughput (Mbps) | Wireless mean throughput (Mbps) | Hybrid wired (Mbps) | Hybrid wireless (Mbps) |
|---:|---:|---:|---:|---:|
| 100 | 9.4258 | 0.1358 | 7.1191 | 0.1372 |
| 200 | 9.6013 | 0.0131 | 7.8967 | 0.0000 |
| 300 | 9.6151 | 0.1368 | 7.8067 | 0.0017 |
| 400 | 9.7922 | 0.0064 | 8.0263 | 0.0000 |
| 500 | 9.9910 | 0.0636 | 8.1038 | 0.0000 |

Detailed interpretation:

- Wired climbs from 9.4258 to 9.9910 Mbps as offered load fills the fixed bottleneck more consistently.
- Hybrid wired follows this, improving from 7.1191 to 8.1038 Mbps while remaining below RED/CoDel/PI/Drop-Tail in this tuning.
- Wireless shows repeated collapse at 200/400/500 pps for Hybrid (0.0000 Mbps), meaning control + contention + route instability often prevent sustained delivery.
- Non-monotonic wireless points (e.g., 100 and 300 above 200/400/500) come from scenario randomness and threshold effects: a small topology/routing difference can move the run from partial delivery to near-outage.

***
\newpage


### 2.2 End-to-End Delay (ms)

Definition: Time from packet generation to successful delivery.

#### 2.2.1 Delay vs Number of Nodes

\imgwh{Report v2/run_20260407_113247/plots/Delay_ms_vs_nNodes.png}{0.95\linewidth}{0.45\textheight}

Exact values used in this plot:

| nNodes | Wired mean delay (ms) | Wireless mean delay (ms) | Hybrid wired (ms) | Hybrid wireless (ms) |
|---:|---:|---:|---:|---:|
| 20 | 123.7188 | 432.5733 | 96.3968 | 422.5451 |
| 40 | 178.1537 | 394.0125 | 155.8157 | 0.0000 |
| 60 | 123.9821 | 452.8643 | 97.7554 | 640.2750 |
| 80 | 175.9301 | 495.5023 | 144.1576 | 464.4903 |
| 100 | 123.8978 | 505.0032 | 97.1971 | 449.6478 |

Detailed interpretation:

- Wired delay remains in a bounded region despite node growth, confirming bottleneck-dominated queueing behavior.
- Wireless delay generally worsens at high density (20 -> 100: 432.5733 -> 505.0032 ms).
- Hybrid wireless has a 0.0000 ms point at n=40 because delivery is zero there; this is outage, not low latency.
- Hybrid wireless spike at n=60 (640.2750 ms) indicates packets that do get delivered are heavily queued/rerouted in that realization.
\newpage

#### 2.2.2 Delay vs Number of Flows

\imgwh{Report v2/run_20260407_113247/plots/Delay_ms_vs_nFlows.png}{0.95\linewidth}{0.45\textheight}

Exact values used in this plot:

| nFlows | Wired mean delay (ms) | Wireless mean delay (ms) | Hybrid wired (ms) | Hybrid wireless (ms) |
|---:|---:|---:|---:|---:|
| 10 | 67.6234 | 239.5387 | 35.1563 | 367.0473 |
| 20 | 70.7556 | 422.9961 | 43.5630 | 482.3692 |
| 30 | 123.9821 | 452.8643 | 97.7554 | 640.2750 |
| 40 | 300.4721 | 463.2252 | 275.6528 | 332.8511 |
| 50 | 460.5137 | 532.1830 | 436.9484 | 394.8615 |

Detailed interpretation:

- This is the strongest delay stressor in the report: wired delay increases about 6.81x from 10 to 50 flows.
- Wireless delay also rises strongly (239.5387 -> 532.1830 ms) as contention and retransmissions grow.
- Hybrid wired delay tracks increasing queue pressure (35.1563 -> 436.9484 ms), showing the control loop cannot fully suppress queue buildup under high concurrency.
- Hybrid wireless is non-monotonic at high flow counts because route and outage effects overlap with queueing effects.
\newpage

#### 2.2.3 Delay vs Node Speed (Wireless)

\imgwh{Report v2/run_20260407_113247/plots/Delay_ms_vs_nodeSpeed.png}{0.95\linewidth}{0.45\textheight}

Exact values used in this plot:

| Node speed (m/s) | Wireless mean delay (ms) | Hybrid (ms) | RED (ms) | CoDel (ms) | PI (ms) | Drop-Tail (ms) |
|---:|---:|---:|---:|---:|---:|---:|
| 5 | 497.6337 | 433.9013 | 522.6653 | 512.8848 | 478.0810 | 540.6361 |
| 10 | 421.9479 | 381.4197 | 428.3193 | 404.9971 | 436.0877 | 458.9156 |
| 15 | 452.8643 | 640.2750 | 528.0383 | 310.4500 | 434.7633 | 350.7947 |
| 20 | 326.6275 | 519.4908 | 0.0000 | 509.7309 | 603.9155 | 0.0000 |
| 25 | 426.3485 | 418.0299 | 545.8451 | 435.4524 | 287.6113 | 444.8040 |

Detailed interpretation:

- Mobility impact is strongly algorithm-specific; there is no single monotonic curve for all AQMs.
- Hybrid has a severe delay spike at 15 m/s (640.2750 ms), then improves by 25 m/s (418.0299 ms).
- RED and Drop-Tail show zero-delay entries at 20 m/s because those runs have zero delivery, not because latency is ideal.
- This subsection is the clearest example that topology dynamics + single-seed sampling can dominate apparent trend smoothness.

***
\newpage

### 2.3 Packet Delivery Ratio (PDR) (%)

Definition: Percentage of transmitted packets successfully delivered.

#### 2.3.1 PDR vs Number of Nodes

\imgwh{Report v2/run_20260407_113247/plots/PDR_pct_vs_nNodes.png}{0.95\linewidth}{0.45\textheight}

Exact values used in this plot:

| nNodes | Wired mean PDR (%) | Wireless mean PDR (%) | Hybrid wired (%) | Hybrid wireless (%) |
|---:|---:|---:|---:|---:|
| 20 | 12.6851 | 1.9082 | 10.2644 | 1.5567 |
| 40 | 12.8549 | 0.1778 | 10.4022 | 0.0000 |
| 60 | 12.6942 | 0.1807 | 10.3067 | 0.0022 |
| 80 | 12.8931 | 4.0518 | 10.5900 | 4.3322 |
| 100 | 12.6956 | 1.6400 | 10.3122 | 1.8144 |

Detailed interpretation:

- Wired PDR is stable around 12.69-12.89% in this sweep because bottleneck behavior is structurally similar across node counts.
- Wireless PDR swings heavily due to outage-like points and route contention (especially at 40/60 nodes).
- Hybrid wireless PDR mirrors this: 1.5567 -> 0.0000 -> 0.0022 -> 4.3322 -> 1.8144.
- The n=80 improvement does not invalidate congestion effects; it indicates a favorable mobility/interference realization at that specific point.
\newpage

#### 2.3.2 PDR vs Number of Flows

\imgwh{Report v2/run_20260407_113247/plots/PDR_pct_vs_nFlows.png}{0.95\linewidth}{0.45\textheight}

Exact values used in this plot:

| nFlows | Wired mean PDR (%) | Wireless mean PDR (%) | Hybrid wired (%) | Hybrid wireless (%) |
|---:|---:|---:|---:|---:|
| 10 | 37.6440 | 0.4920 | 29.2767 | 0.7833 |
| 20 | 18.8870 | 0.3193 | 14.9633 | 0.3767 |
| 30 | 12.6942 | 0.1807 | 10.3067 | 0.0022 |
| 40 | 9.6833 | 0.2668 | 7.9425 | 0.0050 |
| 50 | 7.6871 | 0.1004 | 6.2573 | 0.1653 |

Detailed interpretation:

- PDR degrades strongly with flow count in both topologies, especially wired where queue pressure rises rapidly from 10 to 50 flows.
- Wireless PDR remains extremely low throughout, indicating the hotspot wireless scenario is contention-dominated.
- Hybrid wireless PDR nearly collapses at 30 and 40 flows (0.0022 and 0.0050), consistent with the near-zero throughput values seen earlier.
- The small rebound at 50 flows (0.1653) is a stochastic realization effect, not a stable improvement mode.

***
\newpage


### 2.4 Packet Drop Ratio (%)

Definition: Percentage of packets dropped by queue and congestion processes.

#### 2.4.1 Drop Ratio vs Number of Flows

\imgwh{Report v2/run_20260407_113247/plots/DropRatio_pct_vs_nFlows.png}{0.95\linewidth}{0.45\textheight}

Exact values used in this plot:

| nFlows | Wired mean drop ratio (%) | Wireless mean drop ratio (%) | Hybrid wired (%) | Hybrid wireless (%) |
|---:|---:|---:|---:|---:|
| 10 | 62.3560 | 99.5080 | 70.7233 | 99.2167 |
| 20 | 81.1130 | 99.6807 | 85.0367 | 99.6233 |
| 30 | 87.3058 | 99.8193 | 89.6933 | 99.9978 |
| 40 | 90.3167 | 99.7332 | 92.0575 | 99.9950 |
| 50 | 92.3129 | 99.8996 | 93.7427 | 99.8347 |

Detailed interpretation:

- Drop ratio rises with flow count as expected from queue saturation.
- Wireless drop ratio is already near 100% at all flow points, so throughput/PDR collapse is consistent with this graph.
- Hybrid wired drop increases from 70.7233 to 93.7427%, reflecting aggressive control under heavier multi-flow pressure.
- Hybrid wireless remains around 99.2-100.0%, explaining why wireless throughput/PDR stay low across this sweep.
\newpage

#### 2.4.2 Drop Ratio vs Traffic Rate

\imgwh{Report v2/run_20260407_113247/plots/DropRatio_pct_vs_packetsPerSecond.png}{0.95\linewidth}{0.45\textheight}

Exact values used in this plot:

| Traffic rate (pps) | Wired mean drop ratio (%) | Wireless mean drop ratio (%) | Hybrid wired (%) | Hybrid wireless (%) |
|---:|---:|---:|---:|---:|
| 100 | 62.6300 | 99.4615 | 71.7751 | 99.4561 |
| 200 | 80.9765 | 99.9740 | 84.3538 | 100.0000 |
| 300 | 87.3058 | 99.8193 | 89.6933 | 99.9978 |
| 400 | 90.3016 | 99.9937 | 92.0505 | 100.0000 |
| 500 | 92.0842 | 99.9496 | 93.5794 | 100.0000 |

Detailed interpretation:

- Wired drop increases with offered load, matching queue-growth expectations.
- Wireless drop is effectively saturated near 100% across all rates in this specific setup.
- Hybrid wireless reaches full 100% drop at 200, 400, and 500 pps, matching the zero-throughput points in Section 2.1.3.
- This confirms the current Hybrid tuning is control-first and can become overly conservative in this wireless hotspot regime.

***
\newpage

### 2.5 Energy Consumption (Joules, Wireless)

Definition: Total wireless node energy use over each run.

#### 2.5.1 Energy vs Number of Nodes

\imgwh{Report v2/run_20260407_113247/plots/EnergyConsumed_J_vs_nNodes.png}{0.95\linewidth}{0.45\textheight}

Exact values used in this plot:

| nNodes | Wireless mean energy (J) | Hybrid (J) | RED (J) | CoDel (J) | PI (J) | Drop-Tail (J) |
|---:|---:|---:|---:|---:|---:|---:|
| 20 | 336.8853 | 331.9431 | 340.0695 | 336.1074 | 336.2459 | 340.0605 |
| 40 | 671.6778 | 668.2712 | 672.7421 | 674.3842 | 672.2246 | 670.7671 |
| 60 | 1008.4015 | 1006.3277 | 1007.4558 | 1009.5196 | 1011.7708 | 1006.9335 |
| 80 | 1359.8782 | 1358.3518 | 1360.6837 | 1359.8097 | 1361.6491 | 1358.8966 |
| 100 | 1694.2377 | 1688.3855 | 1706.7844 | 1686.6121 | 1693.2660 | 1696.1404 |

Detailed interpretation:

- Energy scales almost linearly with node count (large slope from 20 to 100).
- Hybrid is among the lowest-energy algorithms at every node count in this sweep.
- Absolute differences are modest at low node counts and become clearer at large node counts.
- Energy advantage does not automatically imply throughput/reliability advantage; it coexists with more conservative delivery behavior.
\newpage

#### 2.5.2 Energy vs Number of Flows

\imgwh{Report v2/run_20260407_113247/plots/EnergyConsumed_J_vs_nFlows.png}{0.95\linewidth}{0.45\textheight}

Exact values used in this plot:

| nFlows | Wireless mean energy (J) | Hybrid (J) | RED (J) | CoDel (J) | PI (J) | Drop-Tail (J) |
|---:|---:|---:|---:|---:|---:|---:|
| 10 | 1009.1338 | 1004.9134 | 1004.5417 | 1010.4572 | 1013.7326 | 1012.0240 |
| 20 | 1012.7099 | 1009.8025 | 1014.8781 | 1014.6319 | 1007.6591 | 1016.5779 |
| 30 | 1008.4015 | 1006.3277 | 1007.4558 | 1009.5196 | 1011.7708 | 1006.9335 |
| 40 | 1010.7591 | 999.3608 | 1015.9292 | 1012.9807 | 1010.1405 | 1015.3840 |
| 50 | 1012.3064 | 1009.5075 | 1012.9687 | 1012.8950 | 1011.0788 | 1015.0821 |

Detailed interpretation:

- Energy is comparatively insensitive to flow count in this setup (small total variation).
- Hybrid is often low-energy, with the strongest point at 40 flows (999.3608 J).
- Because throughput/PDR vary strongly while energy varies mildly, energy-efficiency conclusions should be paired with delivery metrics.
\newpage

#### 2.5.3 Energy vs Node Speed

\imgwh{Report v2/run_20260407_113247/plots/EnergyConsumed_J_vs_nodeSpeed.png}{0.95\linewidth}{0.45\textheight}

Exact values used in this plot:

| Node speed (m/s) | Wireless mean energy (J) | Hybrid (J) | RED (J) | CoDel (J) | PI (J) | Drop-Tail (J) |
|---:|---:|---:|---:|---:|---:|---:|
| 5 | 1023.7507 | 1020.4598 | 1024.3745 | 1022.3519 | 1024.8299 | 1026.7375 |
| 10 | 1019.6233 | 1001.9366 | 1025.5864 | 1021.6352 | 1026.3530 | 1022.6054 |
| 15 | 1008.4015 | 1006.3277 | 1007.4558 | 1009.5196 | 1011.7708 | 1006.9335 |
| 20 | 1016.0773 | 1013.5923 | 1010.3911 | 1015.1269 | 1025.6475 | 1015.6288 |
| 25 | 1010.1248 | 1008.4662 | 1008.9056 | 1009.1714 | 1014.8183 | 1009.2625 |

Detailed interpretation:

- Speed changes energy only modestly (all values remain around ~1000-1026 J).
- Hybrid is lowest or near-lowest at most speed points, especially 10 m/s.
- Unlike throughput/PDR, energy does not show severe collapse signatures, so mobility mainly redistributes delivery behavior rather than dramatically changing total radio energy in this run.

***
\newpage

## 3. Wired Topology Analysis

### 3.1 Throughput and Delay Tradeoff

Observation summary:

- Throughput is mostly fixed by the 10 Mbps bottleneck.
- Delay sensitivity is dominated by flow count and traffic rate, not node count.

Algorithm ranking in wired topology:

- Throughput: Drop-Tail (10.16) ~= RED (10.16) > CoDel (10.11) > PI (10.08) > Hybrid (7.79).
- Delay (lower is better): PI (163.48) < Hybrid (173.40) < CoDel (198.03) < Drop-Tail (232.49) < RED (233.09).

Balanced wired choice:

- PI is best for low delay with near-maximum throughput.
- Hybrid offers good delay but with notable throughput reduction in this dataset.

### 3.2 Parameter Sensitivity

| Parameter | High Sensitivity | Medium Sensitivity | Low Sensitivity |
|---|---|---|---|
| Nodes | Wireless delay | Wireless throughput | Wired throughput |
| Flows | Delay, PDR, drop ratio | Fair-share throughput | Wired node-scale effects |
| Traffic Rate | Delay, PDR, drop ratio | Wired throughput utilization | Node-count-only effects |

Key finding:

- In wired experiments, node scaling has negligible impact, while flow count and offered load strongly affect queueing delay and reliability.

***
\newpage

## 4. Wireless Topology Analysis

### 4.1 Mobility Impact

Observation summary (5 -> 25 m/s):

- Throughput: 3.64 -> 0.42 Mbps (-88.48%) on aggregate speed sweep.
- Delay: 497.63 -> 426.35 ms (-14.32%) on aggregate speed sweep.
- Energy: 1023.75 -> 1010.12 J (-1.33%).

Interpretation:

- Throughput is the most mobility-sensitive metric.
- Delay and energy shifts are smaller and algorithm-dependent.

Mobility robustness notes:

- Throughput at speed sweep: CoDel strongest average, PI weakest.
- Delay at speed sweep: Drop-Tail best average delay in this specific sweep; Hybrid highest average delay.
- Energy at speed sweep: Hybrid best (lowest energy).

### 4.2 Wireless vs Wired Comparison

| Metric | Wired Best | Wireless Best | Performance Gap |
|---|---|---|---|
| Throughput | 10.16 Mbps (Drop-Tail/RED) | 0.68 Mbps (RED) | Wireless is 93.31% lower |
| Delay | 163.48 ms (PI) | 363.68 ms (CoDel) | Wireless is 122.46% higher |
| PDR | 16.67% (Drop-Tail) | 0.93% (CoDel) | Wireless is 94.42% lower |
| Energy | N/A | 1008.19 J (Hybrid) | N/A |

Key insight:

- Topology effects dominate algorithm effects. Wireless mobility and contention impose much harsher constraints than wired bottlenecks.

***
\newpage

## 5. Comparative Analysis

### 5.1 Algorithm Ranking by Category

Overall ranking across all completed runs:

Throughput (higher is better):

1. RED (4.741)
2. CoDel (4.711)
3. Drop-Tail (4.700)
4. PI (4.664)
5. Hybrid (3.675)

Delay (lower is better):

1. CoDel (292.690)
2. Hybrid (292.708)
3. Drop-Tail (328.313)
4. PI (332.267)
5. RED (340.726)

PDR / reliability (higher is better):

1. RED (7.654)
2. CoDel (7.635)
3. Drop-Tail (7.615)
4. PI (7.550)
5. Hybrid (5.872)

Wireless energy efficiency (lower is better):

1. Hybrid (1008.186)
2. CoDel (1012.468)
3. Drop-Tail (1013.969)
4. RED (1014.720)
5. PI (1015.043)
\newpage

### 5.2 Hybrid AQM v2: Design Decisions and Observed Behavior

#### Design breakdown from implementation

Hybrid AQM v2 combines several control layers:

- Delay target control:
  - TargetDelay = 5 ms.
  - MaxDelay = 30 ms in this runner configuration.
- PI core:
  - Kp = 0.4, Ki = 0.04 (runner defaults).
  - Update interval = 20 ms.
- Observation window:
  - 100 ms periodic minimum-delay tracking.
- Anti-windup:
  - Integral term reset/bounded for stability.
- Safety mode:
  - If queue delay exceeds MaxDelay, drop probability is boosted aggressively.
- Queue backstop:
  - Backstop ratio 0.8 to enforce stronger control under backlog growth.

Design intent:

- Keep queue delay bounded under stress.
- React early before tail-drop collapse.
- Trade some throughput/PDR for tighter queue and energy behavior.

#### Measured Hybrid deltas vs baselines

Wired deltas (Hybrid relative to baseline algorithm):

| Baseline | Throughput | Delay (lower better) | Drop Ratio (lower better) | PDR/Fairness |
|---|---|---|---|---|
| vs Drop-Tail | -23.29% | +25.41% better | -4.86% worse | -24.32% |
| vs RED | -23.29% | +25.61% better | -4.86% worse | -24.32% |
| vs PI | -22.67% | -6.07% worse | -4.69% worse | -23.67% |
| vs CoDel | -22.88% | +12.44% better | -4.75% worse | -23.92% |

\newpage

Wireless deltas (Hybrid relative to baseline algorithm):

| Baseline | Throughput | Delay (lower better) | Drop Ratio (lower better) | PDR/Fairness |
|---|---|---|---|---|
| vs Drop-Tail | -3.25% | +4.50% better | -0.01% worse | -1.24% |
| vs RED | -13.62% | +9.32% better | -0.08% worse | -8.76% |
| vs PI | -3.00% | +16.71% better | ~0.00% | -0.52% |
| vs CoDel | -11.97% | -5.09% worse | -0.11% worse | -12.01% |

Conclusion for Hybrid AQM v2:

- Strengths in this run: wireless energy efficiency, competitive delay against several baselines.
- Weaknesses in this run: lower throughput and PDR than RED/CoDel.
- Practical interpretation: current Hybrid tuning behaves as a control-first profile; it protects queue growth at the cost of delivered goodput under wireless hotspot stress.

***

## 6. Key Findings

### 6.1 Wired Networks
1. Throughput is bottleneck-dominated and nearly invariant to node count.
2. Delay is highly sensitive to flow count and traffic rate.
3. PI is strongest for low-delay wired operation; Hybrid provides delay gains over RED/Drop-Tail but with throughput cost.

### 6.2 Wireless Networks
1. Throughput degrades sharply with density and offered load.
2. CoDel/RED outperform on delivery reliability metrics.
3. Hybrid is the most energy-efficient algorithm across wireless sweeps.

### 6.3 Cross-Topology Insights
1. Topology effects are larger than algorithm effects in most metrics.
2. No single algorithm dominates every metric.
3. Hybrid currently behaves as a control-first, energy-efficient design rather than a throughput-maximizing design.

***
\newpage

## 7. Recommendations

### 7.1 For Wired Networks

| Use Case | Recommended Algorithm | Reasoning |
|---|---|---|
| Maximum Throughput | RED or Drop-Tail | Highest wired throughput average in this dataset |
| Minimum Delay | PI | Best wired delay while keeping throughput high |
| Balanced Performance | CoDel | Good compromise across throughput and delay |

### 7.2 For Wireless Networks

| Use Case | Recommended Algorithm | Reasoning |
|---|---|---|
| Maximum Throughput | RED | Highest wireless throughput average |
| Reliability (PDR) | CoDel | Highest wireless PDR and lowest wireless drop ratio |
| Energy Efficiency | Hybrid | Lowest wireless energy consumption |
| Balanced Performance | CoDel | Best overall reliability-delay compromise |

### 7.3 Hybrid AQM v2 Deployment Guidance

Use Hybrid AQM v2 when:

- Energy efficiency is a top objective in wireless deployments.
- Delay control is more important than absolute throughput.
- You can accept lower PDR in exchange for tighter queue control.

Known limitations observed here:

- Throughput deficit vs RED/CoDel in both topologies.
- PDR deficit under high contention.
- Drop ratio is consistently high, indicating aggressive control tuning.

Tuning priorities for next iteration:

- Lower aggressiveness in safety/backstop escalation.
- Re-balance PI gains for throughput preservation.
- Add adaptive mode switching for low-load vs overload regimes.

***
\newpage
 
## 8. Conclusions

The default 175-run sweep reveals a clear trade-off landscape. Wired behavior is bottleneck-limited and mostly stable with respect to node scaling, while wireless behavior is highly sensitive to contention and offered load. Delay and reliability are most affected by flow count and traffic intensity.

Hybrid AQM v2 in its current tuning demonstrates a distinct control philosophy: it is conservative, energy-efficient, and delay-conscious, but not throughput-optimized in this dataset. CoDel and RED remain stronger choices when delivery efficiency is the primary target.

Therefore, the final recommendation is metric-driven deployment: use PI/CoDel/RED where throughput-reliability dominates, and use Hybrid where energy and strict queue control are the main objectives.

### Overall Hierarchy (This Dataset)
1. CoDel (best balanced reliability-delay)
2. RED (best throughput-reliability)
3. PI (best wired delay specialist)
4. Hybrid AQM v2 (best wireless energy specialist)
5. Drop-Tail (baseline reference)

### Future Work
- Tune Hybrid safety/backstop thresholds using automated grid search.
- Evaluate bursty and mixed application traffic models.
- Add Jain fairness index and per-flow statistics.
- Increase topology size and heterogeneous link-rate scenarios.
- Add confidence intervals with repeated random seeds.

***

## Appendix A: Detailed Results Tables

### A.1 Wired Topology Averages

| Metric | Drop-Tail | RED | PI | CoDel | Hybrid v2 |
|---|---|---|---|---|---|
| Avg Throughput (Mbps) | 10.16 | 10.16 | 10.08 | 10.11 | 7.79 |
| Avg Delay (ms) | 232.49 | 233.09 | 163.48 | 198.03 | 173.40 |
| Avg PDR (%) | 16.67 | 16.66 | 16.52 | 16.58 | 12.61 |
| Avg Drop Ratio (%) | 83.33 | 83.34 | 83.48 | 83.42 | 87.39 |

### A.2 Wireless Topology Averages

| Metric | Drop-Tail | RED | PI | CoDel | Hybrid v2 |
|---|---|---|---|---|---|
| Avg Throughput (Mbps) | 0.60 | 0.68 | 0.60 | 0.66 | 0.58 |
| Avg Delay (ms) | 400.18 | 421.45 | 458.86 | 363.68 | 382.19 |
| Avg PDR (%) | 0.83 | 0.90 | 0.82 | 0.93 | 0.82 |
| Avg Drop Ratio (%) | 99.17 | 99.10 | 99.18 | 99.07 | 99.18 |
| Avg Energy (J) | 1013.97 | 1014.72 | 1015.04 | 1012.47 | 1008.19 |

***

## Appendix B: Simulation Files and Data

- Wired simulation: wired_topology3_unified.cc
- Wireless simulation: wifi_mobile_unified.cc
- Orchestrator script: run_unified_final_sweep.py
- Raw results CSV: Report v2/run_20260407_113247/all_results.csv
- Plot directory: Report v2/run_20260407_113247/plots/

***

Document generated: April 7, 2026
Simulation environment: NS-3.43

