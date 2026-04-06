# AQM Playground (Pygame) README

## What This Is
`scratch/visualize_bottleneck_topology.py` is an **interactive traffic playground** for intuition and debugging.

It is designed to help you answer:
- What happens when many moving nodes send many flows?
- How does queue pressure change with different knobs?
- What changes when `singleBottleneck` is ON vs OFF?
- How do RED/CoDel/PIE/DropTail/Hybrid-style drop profiles differ visually?

## What This Is NOT
This is **not** a full ns-3 packet-level simulator.

It is a real-time approximation tool for understanding behavior quickly.
Use your ns-3 `wifi_*.cc` files for final/accurate results.

---

## Actual Logic Implemented
Yes, there is actual logic (not just drawing):

1. **Moving nodes**:
- Nodes have velocity vectors.
- They move every frame and bounce at area boundaries.
- Direction jitters randomly over time.

2. **Flow generation**:
- You set `nFlows` and `packetsPerSecond`.
- Each flow accumulates packet generation over time.
- In `singleBottleneck=true`, all flows use one sender/receiver pair.
- In `singleBottleneck=false`, many src->dst pairs are generated.

3. **Per-flow queue model**:
- Each flow has queue occupancy (`queue_count`).
- Queue is limited by `queueSizePackets`.
- Overflow packets drop.

4. **Algorithm-style early drop model**:
- `droptail`: no early drop.
- `red`: early drop probability based on queue ratio.
- `codel`: early drop probability based on estimated queue delay.
- `pie`: early drop probability based on queue ratio target.
- `hybrid`: blend of RED/CoDel/PIE behavior.

5. **Transmission scheduler**:
- Each source node has TX capacity (`txCapacityPps`).
- Per-source round-robin dequeues packets from active flow queues.

6. **Packet in-flight model**:
- Sent packets travel from source to destination over time.
- Delivery time contributes to average delay.

7. **Live metrics**:
- generated, sent, delivered, dropped
- PDR
- DropRatio
- Throughput (Mbps)
- Avg Delay (ms)

---

## Controls
### Mouse buttons (right panel)
- `Nodes +/-`
- `Algorithm +/-`
- `Flows +/-`
- `Packets/s per flow +/-`
- `Packet size +/-`
- `Queue size +/-`
- `Node speed +/-`
- `TX capacity +/-`
- `Packet travel speed +/-`
- `Hotspot node +/-`
- `Receiver node +/-`
- Toggle buttons:
  - singleBottleneck
  - Pause/Resume
  - Rebuild flow mapping
  - Reset stats
  - Save frame

### Keyboard
- `A`: next algorithm profile
- `SPACE`: pause/resume
- `R`: rebuild flow mapping
- `S`: save frame
- `ESC`: quit

---

## Run Commands
## 1) Interactive mode
```bash
/home/jihad/ns-allinone-3.43/ns-3.43/.venv/bin/python scratch/visualize_bottleneck_topology.py
```

## 2) Stress multi-pair traffic
```bash
/home/jihad/ns-allinone-3.43/ns-3.43/.venv/bin/python scratch/visualize_bottleneck_topology.py \
  --nNodes=30 --nFlows=200 --singleBottleneck=0 --algorithm=red --nodeSpeed=120
```

## 3) Save one frame automatically
```bash
/home/jihad/ns-allinone-3.43/ns-3.43/.venv/bin/python scratch/visualize_bottleneck_topology.py \
  --duration=1.2 --saveFrame=experiment_results_wireless/aqm_playground_frame.png
```

---

## Mapping To ns-3 Parameters (rough)
- `nNodes` -> `--nNodes`
- `nFlows` -> `--nFlows`
- `packetsPerSecond` -> `--packetsPerSecond`
- `packetSize` -> `--packetSize`
- `queueSizePackets` -> `--queueSizePackets`
- `singleBottleneck` -> `--singleBottleneck`
- `hotspotNode` -> `--hotspotNode`
- `bottleneckReceiver` -> `--bottleneckReceiver`

These match your `wifi_*.cc` controls conceptually.

---

## Why Use This Tool
Use it to quickly test ideas before expensive ns-3 runs:
1. Find interesting congestion regimes.
2. Check if a knob change should increase/decrease drops.
3. Build intuition for queue contention and bottleneck pressure.
4. Explain scenarios visually.

Then confirm final conclusions in ns-3 results.
