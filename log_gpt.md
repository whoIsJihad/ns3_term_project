# log_gpt.md

## First: you are not dumb
Feeling overwhelmed here is normal. ns-3 + AQM + wireless has many moving parts.
This file is a simple map so you can rebuild understanding step by step.

---

## What changed (short version)
I changed 6 files:
1. scratch/wifi_hybrid.cc
2. scratch/wifi_red.cc
3. scratch/wifi_codel.cc
4. scratch/wifi_pie.cc
5. scratch/wifi_droptail.cc
6. scratch/run_wireless_sweep.py

Two commits were made:
- 27e44c4: checkpoint: wifi aqm and runner baseline
- d0f7a84: fix wifi aqm sweep: enforce bottleneck and tune runner/load

---

## Big picture (why this was needed)
You reported: RED, CoDel, PIE, DropTail looked almost the same.

Main reasons this can happen:
1. Traffic not forced through one clear bottleneck queue.
2. Load points not in a range where AQM differences become visible.
3. Runner silently accepting odd output or mismatched algorithm rows.

So the fixes did three things:
1. Enforced a real single bottleneck sender->receiver path.
2. Tuned sweep settings to stress queue behavior.
3. Hardened runner parsing and validation.

---

## Deep walkthrough of ONE file (noob mode)
File: scratch/wifi_hybrid.cc

Think of this file in 9 blocks.

### Block 1: defaults
At top of main, default values are set:
- nNodes, nFlows
- packetsPerSecond, packetSize
- queueSizePackets
- hotspotNode, bottleneckReceiver
- timing values (start, stop)

These are just defaults. Command-line args can override them.

### Block 2: command-line bindings
CommandLine cmd; cmd.AddValue(...) maps each variable to a CLI argument.
Example: --nNodes=20 overrides nNodes.

New important arg:
- bottleneckReceiver

### Block 3: safety checks
The if (...) validation rejects bad input like:
- nNodes < 2
- queueSizePackets == 0
- hotspotNode out of range
- bottleneckReceiver out of range
- invalid app/sim timing order

If invalid, program prints reason and exits.

### Block 4: wifi + mobility + routing setup
This creates wireless nodes and stack:
1. Create nodes.
2. Configure WiFi PHY/MAC.
3. Set mobility model and area.
4. Install AODV routing.

### Block 5: queue discipline installation (important)
This is the critical part for AQM comparisons.

For Hybrid:
- tch.SetRootQueueDisc("ns3::HybridAqmV2QueueDisc")

Then:
- if singleBottleneck == true, install queue only on hotspot node device.
- else install on all devices.

Why: this makes queue contention easier to control and compare.

### Block 6: traffic generation loop
For each flow i:
1. Pick src and dst.
2. In bottleneck mode, force src = hotspotNode, dst = bottleneckReceiver.
3. Assign unique UDP port (basePort + i).
4. Create OnOff sender and PacketSink receiver.

Unique ports matter for correct per-flow filtering later.

### Block 7: run simulation
- FlowMonitor is installed.
- Simulator runs until simStopTime.

### Block 8: metric extraction (important)
Flow stats are filtered to include only app UDP flows:
- protocol must be UDP (17)
- destinationPort must be in [basePort, basePort + nFlows)

Then compute:
- Throughput Mbps
- Avg delay ms
- PDR
- Drop ratio

### Block 9: one CSV line output
Prints one line:
algorithm,nNodes,nFlows,pps,nodeSpeed,throughput,delay,pdr,drop

Runner expects exactly this format.

---

## What is different in each wifi file
All 5 files share almost identical structure.
Only queue discipline type (and some queue params) differ.

### wifi_hybrid.cc
- QueueDisc: HybridAqmV2QueueDisc
- No extra parameters set in this file

### wifi_red.cc
- QueueDisc: RedQueueDisc
- Extra params:
  - MinTh = 5
  - MaxTh = 15
  - QW = 0.004

### wifi_codel.cc
- QueueDisc: CoDelQueueDisc
- Extra params:
  - Target = 5 ms
  - Interval = 50 ms

### wifi_pie.cc
- QueueDisc: PieQueueDisc
- Extra params:
  - QueueDelayReference = 5 ms
  - Tupdate = 16 ms
  - A = 0.25
  - B = 2.5

### wifi_droptail.cc
- QueueDisc: FifoQueueDisc (DropTail-like baseline)
- No AQM control loop params

Common changes across all 5 files:
1. Added bottleneckReceiver argument and validation.
2. Added single-bottleneck queue installation logic.
3. Forced src/dst mapping in bottleneck mode.
4. FlowMonitor filters by UDP + port range.
5. Uniform CSV output format.

---

## Runner changes (scratch/run_wireless_sweep.py)

### What it does
Runs all 5 algorithms over parameter combinations and writes CSV.

### Important changes made
1. Stronger sweep points:
   - pps_list = [120, 180, 240, 300]
2. Smaller queue for visible queue effects:
   - QUEUE_SIZE_PACKETS = 20
3. Explicit bottleneck receiver passed:
   - --bottleneckReceiver=1
4. Safer simulation call:
   - subprocess timeout=900
5. Better parsing:
   - scans stdout for valid 9-column CSV line
6. Algorithm guard:
   - skips row if output algorithm name does not match expected algorithm
7. Better debug prints:
   - prints tail of stdout/stderr when parsing fails

---

## Why some runs can still look similar
Even with correct code, algorithms can still look close in some points.
That is normal.

If offered load is too low:
- queue rarely builds
- all methods look similar

If offered load is too high:
- everyone is heavily saturated
- all methods can also look similar

Best comparison zone is usually the middle stress region (near congestion onset).

---

## How to run one quick check
From repo root:

1) One algorithm:
./ns3 run "wifi_red --nNodes=20 --nFlows=8 --packetsPerSecond=300 --packetSize=1024 --queueSizePackets=20 --singleBottleneck=1 --hotspotNode=0 --bottleneckReceiver=1 --nodeSpeed=0 --pauseTime=0 --areaSize=80 --maxRangeFactor=3.0 --appStartTime=5 --appStopTime=15 --simStopTime=20"

2) Full sweep:
/home/jihad/ns-allinone-3.43/ns-3.43/.venv/bin/python scratch/run_wireless_sweep.py

---

## How to read one output row
Example row shape:
red,20,8,300,0,1.72,452.5,8.52,91.48

Meaning:
1. red: algorithm name
2. 20: nodes
3. 8: flows
4. 300: packets per second per flow
5. 0: node speed
6. 1.72: total throughput Mbps
7. 452.5: average delay ms
8. 8.52: packet delivery ratio (%)
9. 91.48: drop ratio (%)

---

## Change-by-file log (explicit)

### scratch/wifi_hybrid.cc
- Added bottleneckReceiver variable + CLI argument.
- Added bottleneckReceiver validation.
- In singleBottleneck mode, queue installed only on hotspot device.
- In singleBottleneck mode, all flows target bottleneckReceiver.
- Kept Hybrid queue disc selection.

### scratch/wifi_red.cc
- All common changes above.
- Added RED parameters (MinTh, MaxTh, QW).

### scratch/wifi_codel.cc
- All common changes above.
- Added CoDel parameters (Target, Interval).

### scratch/wifi_pie.cc
- All common changes above.
- Added PIE parameters (QueueDelayReference, Tupdate, A, B).

### scratch/wifi_droptail.cc
- All common changes above.
- Keeps FifoQueueDisc baseline.

### scratch/run_wireless_sweep.py
- Updated sweep ranges.
- Added bottleneck receiver argument forwarding.
- Improved run_sim parsing/diagnostics.
- Added expected-algorithm consistency check.

---

## If you feel lost, read in this order
1. scratch/wifi_hybrid.cc only.
2. Compare with scratch/wifi_red.cc (look only at queue setup block).
3. Compare with codel/pie/droptail (same idea).
4. Then read runner file.

That is enough to understand 90% of the workflow.

---

## Quick Q and A (from questions.codex.txt)

### What is hotspot node?
The hotspot node is the common sender when singleBottleneck=true.
All app flows start from this node.

### What is queue contention?
Many flows trying to use the same queue at the same time.
If contention is high, delay and drop increase.

### How traffic generation works
For each flow i:
1. choose src/dst (or force hotspot->bottleneckReceiver in bottleneck mode),
2. assign flowPort = basePort + i,
3. install UDP OnOff sender,
4. install UDP sink on receiver for that same port.

### Why different ports?
Different ports make each flow identifiable.
This is required for clean FlowMonitor filtering and per-experiment metrics.

### How final metrics are computed
Only app UDP flows in the port range are counted.
Then totals are converted into throughput, average delay, PDR, and drop ratio.

### What does bottleneck mode look like?
All flows are logically:
hotspotNode -> bottleneckReceiver

So one sender pushes many flows toward one receiver, creating queue pressure.

Python visual files:
- script: scratch/visualize_bottleneck_topology.py (pygame based)
- diagram: experiment_results_wireless/bottleneck_topology_pygame.png

Run example:
/home/jihad/ns-allinone-3.43/ns-3.43/.venv/bin/python scratch/visualize_bottleneck_topology.py --nNodes=10 --hotspotNode=0 --bottleneckReceiver=1 --nFlows=8 --saveFrame=experiment_results_wireless/bottleneck_topology_pygame.png

---

## Final note
This code is now in a cleaner shape for controlled AQM comparisons.
If you want, next step can be a second doc that is only diagrams + one-page cheat sheet (zero jargon).