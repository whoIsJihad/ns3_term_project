# Hybrid AQM v2 Defense Q&A and Tradeoffs

This document is a defense guide for design decisions in `hybrid-aqm-v2-queue-disc.cc` and how those decisions affect throughput, delay, stability, and energy.

## 1) What problem is Hybrid AQM v2 trying to solve?
Q: Why not use pure Drop-Tail, RED, CoDel, or PIE?
A: Each baseline is strong on one axis but weak on others under mixed stress. Hybrid v2 combines:
- PI-style feedback for continuous control (`Kp`, `Ki`).
- Delay safety threshold (`MaxDelay`) for emergency behavior.
- Queue backstop (`QueueBackstop`) for backlog runaway protection.
- Observation-window minimum-delay tracking to reduce noisy reactions.

Tradeoff:
- Better control under stress and often better energy behavior.
- Can become conservative and sacrifice throughput/PDR if tuned too aggressively.

## 2) Why keep an observation window?
Q: What does `ObservationWindow` do?
A: It tracks `m_minQueueDelay` over a window and uses that in control updates. This is a noise-filtering choice.

Why useful:
- Instant queue delay can be bursty.
- Minimum delay over a short window is a more stable congestion signal than one sample.

If window is too short:
- Controller chases burst noise.
- More oscillation and jitter in drop probability.

If window is too long:
- Controller reacts late to real congestion shifts.
- Queue can grow before control catches up.

## 3) Why keep an update interval?
Q: Why not update PI every packet?
A: `UpdateInterval` rate-limits control updates (`if (now - m_lastUpdate < m_updateInterval) return;`).

Why useful:
- Prevents over-reactive control from micro-variations.
- Makes loop dynamics more predictable.

If update interval is too small:
- High control chatter.
- Can amplify oscillation and over-dropping.

If update interval is too large:
- Slow adaptation.
- Queue growth and delay spikes before correction.

## 4) What happens if `Kp` increases?
Q: What is the `Kp` effect?
A: `Kp` multiplies immediate error (`delay - target`). Higher `Kp` means stronger instant reaction.

Higher `Kp`:
- Pros: faster congestion response, lower chance of long queue buildup.
- Cons: more overshoot risk, bigger drop-probability swings, possible throughput loss.

Lower `Kp`:
- Pros: smoother behavior.
- Cons: slower correction, more persistent queueing delay.

## 5) What happens if `Ki` increases?
Q: What is the `Ki` effect?
A: `Ki` integrates historical error (`m_integralError`). It removes long-term bias.

Higher `Ki`:
- Pros: better correction of sustained delay error.
- Cons: stronger windup risk, delayed overshoot, more persistent aggressive dropping.

Lower `Ki`:
- Pros: safer, less integral-driven oscillation.
- Cons: may not eliminate steady-state error.

## 6) What is anti-windup here?
Q: What is windup, and how does this code limit it?
A: Windup is when integral error grows too large and destabilizes control. Current code uses:
- Integral reset near small error (`abs(error) < 100us -> integral = 0`).
- Explicit integral clamp (`[-50000, 50000]`).
- Periodic reset with observation window rollover.

Tradeoff:
- Better stability and faster recovery from large disturbances.
- Too much reset/clamp can reduce long-horizon correction power.

## 7) Why safety mode (`MaxDelay`) exists?
Q: Why force high drop probability above max delay?
A: Safety mode is an emergency brake:
- If current delay exceeds `MaxDelay`, drop probability is boosted toward at least 0.80.

Why useful:
- Prevents long-latency collapse.
- Drains queue aggressively under runaway delay.

Tradeoff:
- Can sharply reduce throughput/PDR when triggered frequently.
- Better for strict delay protection than for throughput maximization.

## 8) Why queue backstop exists?
Q: Why use `QueueBackstop` if delay control already exists?
A: Delay-only signals can lag in some scenarios. Backstop is a direct queue-occupancy guard:
- If packets exceed threshold, drop probability is multiplicatively boosted.

Why useful:
- Adds backlog containment layer.
- Helps avoid catastrophic queue growth.

Tradeoff:
- If threshold is too low or boost too strong, controller over-drops and hurts delivery.

## 9) Why Hybrid throughput can look low in wireless (simple reading)
Q: Why does Hybrid underperform throughput in some wireless points?

A: Think of it as three effects happening together.

1) The wireless channel is unstable:
- Collisions, retries, and route changes reduce delivery even before queue policy is considered.

2) This scenario is hotspot-heavy:
- Many senders pressure the same bottleneck region.
- Queue pressure rises quickly.

3) Hybrid is safety-first when pressure is high:
- `MaxDelay` safety and `QueueBackstop` can raise drop probability aggressively.
- That protects delay growth, but can reduce goodput/PDR.

How to read spikes and dips:
- One seed per point means each point has different geometry and mobility realization.
- So non-monotonic wireless curves are expected.
- Very low throughput at one point is usually "channel + topology + conservative control" together, not a single code bug by itself.

## 10) Balanced tuning guide (moderate throughput, moderate delay, lower jitter)
Target profile:
- Not max throughput.
- Not minimum delay at any cost.
- Stable behavior with fewer oscillations.

Recommended tuning order (do not tune everything at once):

1) Set loop smoothness first:
- `UpdateInterval`: increase slightly if drop probability jitters too fast.
- `ObservationWindow`: increase slightly if delay signal is noisy.

2) Set reaction strength:
- `Kp`: reduce a bit if oscillation is high; increase a bit if queues react too slowly.
- `Ki`: keep conservative first; increase only if delay bias stays high for long periods.

3) Set safety aggressiveness:
- `MaxDelay`: if throughput is too low due to frequent emergency mode, increase a little.
- `QueueBackstop`: if drops are too aggressive under medium load, raise threshold or reduce boost strength.

Symptom to parameter map:

| If you observe this | Tune this first | Typical direction |
|---|---|---|
| Throughput too low + drop ratio very high | `MaxDelay`, `QueueBackstop` | Less aggressive safety/backstop |
| Delay too high but throughput OK | `Kp` then `Ki` | Slightly stronger PI response |
| Delay/throughput oscillate point-to-point | `UpdateInterval`, `ObservationWindow` | Smoother (larger) windows/interval |
| Good delay but poor PDR | Safety/backstop first, then `Kp` | Reduce over-drop before PI increase |
| Slow recovery after congestion clears | `Kp` then small `Ki` increase | Faster but still stable reaction |

Practical balanced-start idea:
- Keep `Ki` conservative.
- Use moderate `Kp`.
- Avoid very strict safety thresholds at first.
- Run repeated seeds and compare mean plus variance before deciding.

## 11) Quick defense lines for viva/presentation
- "Hybrid v2 intentionally prioritizes control stability and queue protection over raw throughput under overload."
- "Observation and update windows are loop-stability tools; they reduce noisy control decisions and avoid per-packet overreaction."
- "`Kp` sets reaction speed; `Ki` sets long-term bias correction. Anti-windup prevents integral-driven instability."
- "Wireless throughput loss is largely topology + contention + hotspot stress interacting with conservative drop policy, not a single isolated coding defect."

## 12) Recommended next experiments
- Grid search over (`Kp`, `Ki`, `MaxDelay`, `QueueBackstop`) with repeated random seeds.
- Separate tuning profiles for wired and wireless.
- Adaptive mode switch: low-load mode vs overload mode.
- Add confidence intervals and outage-frequency metrics, not only mean values.

## 13) How each algorithm works (detailed but readable)

### Drop-Tail
- Core idea: FIFO queue, drop only when full.
- Signal used: queue full event only (very late congestion signal).
- Behavior:
- Low complexity and predictable implementation.
- Tends to build long queues under load (bufferbloat risk).
- Produces bursty loss when queue fills.

### RED
- Core idea: early probabilistic dropping before full queue.
- Signal used: average queue length (EWMA-like smoothing).
- Behavior:
- Starts dropping/marking gradually between min/max thresholds.
- Aims to avoid full-queue collapse and synchronize losses less harshly than Drop-Tail.
- Sensitive to threshold tuning.

### PI (PIE-like control style in this comparison)
- Core idea: feedback control using proportional + integral terms.
- Signal used: queue delay/error against target.
- Behavior:
- `Kp` reacts to current error.
- `Ki` removes sustained bias.
- Can keep delay tighter than queue-length-only schemes if tuned well.

### CoDel
- Core idea: control packet sojourn time directly.
- Signal used: minimum sojourn delay over interval versus target.
- Behavior:
- Enters dropping state when persistent delay exceeds target.
- Interval logic reduces sensitivity to short bursts.
- Often robust without heavy manual tuning.

### Hybrid AQM v2
- Core idea: combine PI feedback with explicit safety and backlog protection.
- Signals used: delay error, observation-window minimum delay, max-delay safety trigger, queue backstop occupancy.
- Behavior:
- PI gives continuous control.
- Safety path prevents runaway latency.
- Backstop limits backlog growth under hotspots.
- Can be more conservative under severe wireless contention.

## 14) Where each algorithm shines in real life

| Algorithm | Real-life sweet spot | Why it works there |
|---|---|---|
| Drop-Tail | Small/simple networks, legacy devices, low-ops environments | Minimal complexity and universal availability |
| RED | Core/edge routers with mixed traffic where early signaling helps | Avoids hard full-queue behavior when tuned correctly |
| PI | Managed networks needing explicit delay target behavior | Control-theoretic tuning can enforce delay policy |
| CoDel | General Internet access links, latency-sensitive traffic, minimal tuning preference | Sojourn-time control is robust across varied loads |
| Hybrid AQM v2 | Energy-aware wireless or control-priority deployments with hotspot risk | Multi-layer protection handles delay/backlog stress |

## 15) Tradeoffs of all five algorithms

| Algorithm | Throughput tendency | Delay tendency | Jitter tendency | Tuning burden | Main risk |
|---|---|---|---|---|---|
| Drop-Tail | High until collapse | Often high under load | Can spike when queue fills | Very low | Bufferbloat and burst loss |
| RED | Usually strong when tuned | Medium | Medium | Medium-high | Poor tuning can underperform badly |
| PI | Medium-high | Good when stable | Can oscillate if aggressive | High | Control instability/windup sensitivity |
| CoDel | Strong balanced behavior | Often low-medium | Often stable | Low-medium | Can still drop hard in extreme contention |
| Hybrid AQM v2 | Conservative under stress | Delay-protective | Can be stable if windows tuned | High | Throughput/PDR loss if safety path too aggressive |

Balanced-run guidance across all 5:
- If you want moderate throughput + moderate delay + lower jitter, start from CoDel or a softly tuned Hybrid/PI profile.
- Avoid extremely aggressive safety or very small control intervals.
- Validate with repeated seeds and check variance, not only mean.

## 16) Full pipeline rerun (fresh images + fresh report)

From project root:

```shell
source .venv/bin/activate
python3 scratch/run_unified_final_sweep.py --run-name final
```

What you get in the new timestamped folder under `experiment_results/`:
- `all_results.csv`
- `plots/` (fresh images)
- `final_report.md`
- `graph_values_reference.md` and `graph_values_reference.csv`
- `graph_values_latest.md` and `graph_values_latest.csv`

If you want only regenerate plots/report from an existing run folder:

```shell
python3 scratch/run_unified_final_sweep.py --plots-only --output-dir "report stuff/run_20260407_113247" --skip-build
```
