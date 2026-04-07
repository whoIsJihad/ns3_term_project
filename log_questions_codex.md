# Answers: questions.codex.txt

Date: 2026-04-07

## Q1) Topology comment: "Topology 3 (scaled): many sources -> agg router -> core router -> destination."

Yes, that comment is accurate for the wired unified simulator.

Code proof:
- Topology comment is in [scratch/wired_topology3_unified.cc](scratch/wired_topology3_unified.cc#L222).
- Nodes are created as `nNodes + 2` in [scratch/wired_topology3_unified.cc](scratch/wired_topology3_unified.cc#L224).
  - Sources: `0 .. nNodes-2`
  - Destination host: `nNodes-1`
  - Aggregation router: `nNodes`
  - Core router: `nNodes+1`

Why this shape is used:
- It creates a clear bottleneck where different AQM algorithms can be compared under contention.

## Q2) Why this check exists?

```cpp
if (nFlows > static_cast<uint32_t>(65535 - basePort)) {
    std::cerr << "nFlows exceeds port range\n";
    return 2;
}
```

Short answer:
- UDP/TCP destination port is 16-bit, valid range is 0..65535.
- This simulator maps each flow to a unique destination port: `basePort + flowId`.
- If `nFlows` exceeds available ports after `basePort`, ports would overflow or collide.

Code proof:
- Check in wired: [scratch/wired_topology3_unified.cc](scratch/wired_topology3_unified.cc#L200)
- Port assignment per flow: [scratch/wired_topology3_unified.cc](scratch/wired_topology3_unified.cc#L283)
- Same logic exists in wireless: [scratch/wifi_mobile_unified.cc](scratch/wifi_mobile_unified.cc#L144)

Can two different destinations share the same port?
- In real networking: yes, because 5-tuple differs.
- In this simulation design: we intentionally use unique destination ports per flow to keep accounting/filtering simple and stable.

## Q3) Move validation checks into separate function

Your suggestion is good.

Current state:
- Validation checks are inline in `main()`.
- Wired inline checks near [scratch/wired_topology3_unified.cc](scratch/wired_topology3_unified.cc#L200).
- Wireless inline checks near [scratch/wifi_mobile_unified.cc](scratch/wifi_mobile_unified.cc#L142).

Recommended refactor:
- Add `ValidateArgs(...)` helper in each `.cc` file.
- Keep `main()` for setup flow only.
- Return `bool` plus error message (or print directly and return false).

I did not apply this refactor yet in this step because you asked for written answers here.

## Q4) What are TxPacket and RxPacket exactly?

In this code, these values come from FlowMonitor stats per flow.

Meaning:
- `txPackets`: packets transmitted by sender for that flow.
- `rxPackets`: packets successfully received at destination for that flow.

Where summed:
- [scratch/wired_topology3_unified.cc](scratch/wired_topology3_unified.cc#L338)
- [scratch/wired_topology3_unified.cc](scratch/wired_topology3_unified.cc#L339)

How used:
- `PDR = rxPackets / txPackets * 100`
  - [scratch/wired_topology3_unified.cc](scratch/wired_topology3_unified.cc#L372)
- `DropRatio = (txPackets - rxPackets) / txPackets * 100`
  - [scratch/wired_topology3_unified.cc](scratch/wired_topology3_unified.cc#L373)

So practically:
- If sender tried 1000 packets and receiver got 900:
  - `txPackets=1000`, `rxPackets=900`, PDR=90%, DropRatio=10%.

## Q5) How parameters are changed and run-count logic

Important: current runner is NOT full Cartesian product over all axes.

It uses one-factor-at-a-time sweeps:
- Build cases in [scratch/run_unified_final_sweep.py](scratch/run_unified_final_sweep.py#L535)
- Wired excludes speed sweep in [scratch/run_unified_final_sweep.py](scratch/run_unified_final_sweep.py#L731)
- Wireless includes speed sweep in [scratch/run_unified_final_sweep.py](scratch/run_unified_final_sweep.py#L732)
- Final run count formula in [scratch/run_unified_final_sweep.py](scratch/run_unified_final_sweep.py#L734)

So total runs are:
- `(len(nodes)+len(flows)+len(traffic_rates)) * len(wired_algorithms)`
- plus
- `(len(nodes)+len(flows)+len(traffic_rates)+len(speeds)) * len(wireless_algorithms)`

This is why you do NOT get:
- `10 * node_list * flow_list * trafficrates * speeds`.

About default WiFi speed never zero:
- Runner defaults are non-zero:
  - `--speeds` default `[5,10,15,20,25]` at [scratch/run_unified_final_sweep.py](scratch/run_unified_final_sweep.py#L601)
  - `--base-speed` default `15` at [scratch/run_unified_final_sweep.py](scratch/run_unified_final_sweep.py#L606)
- But user can still pass zero manually unless we enforce a validation rule.

If you want strict rule:
- Add validation in runner to reject `base_speed <= 0` and any `speeds` containing `<= 0`.

## Extra note: you currently have two runner files

I can see both:
- [scratch/run_unified_final_sweep.py](scratch/run_unified_final_sweep.py)
- [scratch/Report/run_unified_final_sweep.py](scratch/Report/run_unified_final_sweep.py)

Use the first one as the active runner unless you intentionally maintain two versions.
