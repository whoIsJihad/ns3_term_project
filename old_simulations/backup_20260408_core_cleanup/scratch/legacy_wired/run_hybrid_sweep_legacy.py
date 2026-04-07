#!/usr/bin/env python3
"""Unified AQM experiment pipeline.

Features:
- One script to build, run all topologies/algorithms, aggregate CSVs.
- Predefined scenario profiles (high-stress, high-rtt, low-rtt, balanced).
- Interactive mode for user input.
- Optional graph generation into user-defined output folder.
"""

from __future__ import annotations

import argparse
import csv
import itertools
import shutil
import subprocess
import sys
from dataclasses import dataclass
from datetime import datetime
from pathlib import Path
from typing import List

# =============================================================================
# READ THIS FIRST: HOW THIS RUNNER WORKS
# =============================================================================
# This file is the single orchestrator for all AQM simulation sweeps.
#
# Execution pipeline (high level):
# 1) main() parses CLI arguments and validates them.
# 2) main() builds SweepConfig entries (profile-based or custom lists).
# 3) main() loops over (config, algorithm, topology).
# 4) For each loop iteration, run_single() builds ONE ns-3 command line.
# 5) ns-3 runs the selected scratch/<algorithm>_topology<id>.cc program.
# 6) That C++ program appends one row to a raw CSV file in output_dir/raw/.
# 7) main() reads the last raw row and appends one normalized row to
#    output_dir/all_results.csv.
# 8) Optional: graphs and review markdown are generated from all_results.csv.
#
# Where to change behavior quickly:
# - Add/modify CLI knobs: search for parser.add_argument(...) in main().
# - Change per-run ns-3 arguments: edit run_single().
# - Change master CSV columns: write_master_header() + append_master_row(...).
# =============================================================================

VALID_ALGOS = ("hybrid", "red", "codel", "pie", "droptail")
VALID_TOPOS = (1, 2, 3)

PROFILE_LIBRARY = {
    "balanced": {
        "bandwidths": [10, 50, 100],
        "latencies": [10, 50],
        "queue_sizes": [100],
        "sim_times": [30.0],
        "incoming_pressure_ratio_t1": 20,
        "incoming_pressure_ratio_t2": 25,
        "incoming_pressure_ratio_t3": 30,
        "aggregate_pressure_ratio_t3": 5,
        "description": "General baseline sweep",
    },
    "high-stress": {
        "bandwidths": [5, 10],
        "latencies": [20, 50, 100],
        "queue_sizes": [50, 100],
        "sim_times": [30.0],
        "incoming_pressure_ratio_t1": 30,
        "incoming_pressure_ratio_t2": 35,
        "incoming_pressure_ratio_t3": 40,
        "aggregate_pressure_ratio_t3": 8,
        "description": "Congestion-heavy scenarios",
    },
    "low-rtt": {
        "bandwidths": [10, 50, 100],
        "latencies": [5, 10],
        "queue_sizes": [100, 200],
        "sim_times": [30.0],
        "incoming_pressure_ratio_t1": 15,
        "incoming_pressure_ratio_t2": 20,
        "incoming_pressure_ratio_t3": 24,
        "aggregate_pressure_ratio_t3": 4,
        "description": "Datacenter/LAN-like latency",
    },
    "high-rtt": {
        "bandwidths": [10, 50, 100],
        "latencies": [80, 120, 200],
        "queue_sizes": [100, 200],
        "sim_times": [30.0],
        "incoming_pressure_ratio_t1": 22,
        "incoming_pressure_ratio_t2": 28,
        "incoming_pressure_ratio_t3": 34,
        "aggregate_pressure_ratio_t3": 6,
        "description": "WAN/satellite-like latency",
    },
}

DEFAULT_PRESSURE = {
    "incoming_pressure_ratio_t1": 20,
    "incoming_pressure_ratio_t2": 25,
    "incoming_pressure_ratio_t3": 30,
    "aggregate_pressure_ratio_t3": 5,
}


@dataclass(frozen=True)
class SweepConfig:
    profile: str
    bandwidth: int
    latency: int
    queue_size: int
    sim_time: float
    incoming_pressure_ratio_t1: int
    incoming_pressure_ratio_t2: int
    incoming_pressure_ratio_t3: int
    aggregate_pressure_ratio_t3: int


def parse_int_list(text: str) -> List[int]:
    return [int(v.strip()) for v in text.split(",") if v.strip()]


def parse_float_list(text: str) -> List[float]:
    return [float(v.strip()) for v in text.split(",") if v.strip()]


def parse_string_list(text: str) -> List[str]:
    return [v.strip().lower() for v in text.split(",") if v.strip()]


def run_command(command: list[str], cwd: Path, dry_run: bool) -> int:
    print(f"$ {' '.join(command)}")
    if dry_run:
        return 0
    proc = subprocess.run(command, cwd=str(cwd), check=False)
    return proc.returncode


def build_once(ns3_path: Path, dry_run: bool) -> int:
    print("Running initial build...")
    return run_command([str(ns3_path)], cwd=ns3_path.parent, dry_run=dry_run)


def resolve_pressure(profile_values: dict[str, int], args: argparse.Namespace) -> dict[str, int]:
    resolved = {
        "incoming_pressure_ratio_t1": (
            args.incoming_pressure_ratio_t1
            if args.incoming_pressure_ratio_t1 is not None
            else profile_values["incoming_pressure_ratio_t1"]
        ),
        "incoming_pressure_ratio_t2": (
            args.incoming_pressure_ratio_t2
            if args.incoming_pressure_ratio_t2 is not None
            else profile_values["incoming_pressure_ratio_t2"]
        ),
        "incoming_pressure_ratio_t3": (
            args.incoming_pressure_ratio_t3
            if args.incoming_pressure_ratio_t3 is not None
            else profile_values["incoming_pressure_ratio_t3"]
        ),
        "aggregate_pressure_ratio_t3": (
            args.aggregate_pressure_ratio_t3
            if args.aggregate_pressure_ratio_t3 is not None
            else profile_values["aggregate_pressure_ratio_t3"]
        ),
    }
    if any(v <= 0 for v in resolved.values()):
        raise ValueError("Pressure ratio knobs must be positive integers.")
    return resolved


def build_configs_from_profiles(
    profile_names: list[str], args: argparse.Namespace
) -> list[SweepConfig]:
    configs: list[SweepConfig] = []
    for profile in profile_names:
        p = PROFILE_LIBRARY[profile]
        pressure = resolve_pressure(
            {
                "incoming_pressure_ratio_t1": p["incoming_pressure_ratio_t1"],
                "incoming_pressure_ratio_t2": p["incoming_pressure_ratio_t2"],
                "incoming_pressure_ratio_t3": p["incoming_pressure_ratio_t3"],
                "aggregate_pressure_ratio_t3": p["aggregate_pressure_ratio_t3"],
            },
            args,
        )
        for vals in itertools.product(
            p["bandwidths"],
            p["latencies"],
            p["queue_sizes"],
            p["sim_times"],
        ):
            configs.append(SweepConfig(profile, *vals, *pressure.values()))
    return configs


def build_configs_custom(args: argparse.Namespace) -> list[SweepConfig]:
    configs: list[SweepConfig] = []
    pressure = resolve_pressure(DEFAULT_PRESSURE, args)
    for vals in itertools.product(
        args.bandwidths,
        args.latencies,
        args.queue_sizes,
        args.sim_times,
    ):
        configs.append(SweepConfig("custom", *vals, *pressure.values()))
    return configs


def normalize_algorithm_name(name: str) -> str:
    low = name.strip().lower()
    mapping = {
        "hybridaqm": "hybrid",
        "hybrid": "hybrid",
        "red": "red",
        "codel": "codel",
        "pie": "pie",
        "droptail": "droptail",
    }
    return mapping.get(low, low)


def get_last_result_row(csv_file: Path) -> dict[str, str] | None:
    if not csv_file.exists():
        return None

    last: dict[str, str] | None = None
    with csv_file.open("r", newline="") as f:
        reader = csv.DictReader(f)
        for row in reader:
            last = row
    return last


def write_master_header(master_csv: Path) -> None:
    """Write the canonical master CSV schema.

    Important:
    - Keep this header aligned with append_master_row(...).
    - If you add a new field in appended rows, add the matching header here.
    """
    with master_csv.open("w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(
            [
                "RunId",
                "Profile",
                "Algorithm",
                "Topology",
                "Bandwidth(Mbps)",
                "Latency(ms)",
                "QueueSize(packets)",
                "SimulationTime(s)",
                "IncomingPressureRatioT1",
                "IncomingPressureRatioT2",
                "IncomingPressureRatioT3",
                "AggregatePressureRatioT3",
                "EffectiveIncomingPressureRatio",
                "EffectiveAggregatePressureRatio",
                "HybridQdiscMaxSizePackets",
                "HybridQueueBackstopPackets",
                "HybridTargetDelayMs",
                "HybridMaxDelayMs",
                "HybridKp",
                "HybridKi",
                "HybridUpdateIntervalMs",
                "HybridObservationWindowMs",
                "HybridDeviceQueueSizePackets",
                "AccessDelayMs",
                "MediumDelayMs",
                "Flow2StartTime",
                "Flow3StartTime",
                "AvgQueueDelay(ms)",
                "AvgThroughput(Mbps)",
                "AvgLoss(%)",
                "FairnessIndex",
                "RawOutputFile",
            ]
        )


def append_master_row(master_csv: Path, row: list[object]) -> None:
    with master_csv.open("a", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(row)


def run_single(
    ns3_path: Path,
    algorithm: str,
    topology: int,
    config: SweepConfig,
    hybrid_t1_pressure_cap: int | None,
    hybrid_qdisc_max_size_packets: int | None,
    hybrid_backstop_packets: int | None,
    hybrid_backstop_ratio: float,
    hybrid_target_delay_ms: float,
    hybrid_max_delay_ms: float,
    hybrid_kp: float,
    hybrid_ki: float,
    hybrid_update_interval_ms: float,
    hybrid_observation_window_ms: float,
    hybrid_device_queue_size_packets: int,
    raw_dir: Path,
    run_index: int,
    total_runs: int,
    dry_run: bool,
    access_delay_ms: float,
    medium_delay_ms: float,
    flow2_start_time: float,
    flow3_start_time: float,
) -> tuple[int, Path, int, int, int, int]:
    """Build and run one ns-3 simulation command.

    Returns:
    - exit code
    - raw output CSV path written by the topology C++ file
    - effective incoming pressure ratio used for this run
    - effective aggregate pressure ratio used for this run (topology 3)
    - effective Hybrid qdisc max packets (or 0 for non-hybrid)
    - effective Hybrid backstop packets (or 0 for non-hybrid)

    Flow of values in this function:
    - SweepConfig gives base sweep values (bw/lat/queue/sim-time/pressure).
    - Generic topology knobs are added for all algorithms when relevant:
      accessDelayMs, mediumDelayMs, flow2StartTime, flow3StartTime.
    - Hybrid-only knobs are appended only when algorithm == "hybrid".
    """
    program_name = f"scratch/{algorithm}_topology{topology}"
    output_file = raw_dir / f"{algorithm}_topology{topology}_results.csv"

    incoming_ratio_by_topology = {
        1: config.incoming_pressure_ratio_t1,
        2: config.incoming_pressure_ratio_t2,
        3: config.incoming_pressure_ratio_t3,
    }

    effective_incoming_ratio = incoming_ratio_by_topology[topology]
    if algorithm == "hybrid" and topology == 1 and hybrid_t1_pressure_cap is not None:
        effective_incoming_ratio = min(effective_incoming_ratio, hybrid_t1_pressure_cap)

    # Base knobs sent to every topology program.
    args = [
        f"--bandwidth={config.bandwidth}",
        f"--latency={config.latency}",
        f"--queueSize={config.queue_size}",
        f"--simulationTime={config.sim_time}",
        f"--accessDelayMs={access_delay_ms}",
        f"--incomingPressureRatio={effective_incoming_ratio}",
        f"--outputFile={output_file}",
    ]

    # Topology-specific generic knobs:
    # - topology 2/3: second flow start time
    # - topology 3: medium link delay + third flow start time
    if topology >= 2:
        args.append(f"--flow2StartTime={flow2_start_time}")

    if topology == 3:
        args.append(f"--mediumDelayMs={medium_delay_ms}")
        args.append(f"--flow3StartTime={flow3_start_time}")
    effective_qdisc_max_packets = 0
    effective_backstop_packets = 0
    # Hybrid-only queue/controller knobs.
    if algorithm == "hybrid":
        effective_qdisc_max_packets = (
            hybrid_qdisc_max_size_packets
            if hybrid_qdisc_max_size_packets is not None
            else config.queue_size
        )
        if hybrid_backstop_packets is not None:
            effective_backstop_packets = hybrid_backstop_packets
        else:
            effective_backstop_packets = max(
                1,
                int(round(effective_qdisc_max_packets * hybrid_backstop_ratio)),
            )
        if effective_backstop_packets >= effective_qdisc_max_packets:
            effective_backstop_packets = max(1, effective_qdisc_max_packets - 1)

        args.extend(
            [
                f"--qdiscMaxSizePackets={effective_qdisc_max_packets}",
                f"--queueBackstopPackets={effective_backstop_packets}",
                f"--targetDelayMs={hybrid_target_delay_ms}",
                f"--maxDelayMs={hybrid_max_delay_ms}",
                f"--kp={hybrid_kp}",
                f"--ki={hybrid_ki}",
                f"--updateIntervalMs={hybrid_update_interval_ms}",
                f"--observationWindowMs={hybrid_observation_window_ms}",
                f"--deviceQueueSizePackets={hybrid_device_queue_size_packets}",
            ]
        )

    effective_aggregate_ratio = 0
    if topology == 3:
        effective_aggregate_ratio = config.aggregate_pressure_ratio_t3
        args.append(f"--aggregatePressureRatio={effective_aggregate_ratio}")

    # This final string is exactly what "./ns3 run ..." receives.
    ns3_run_argument = f"{program_name} {' '.join(args)}"
    command = [str(ns3_path), "run", ns3_run_argument]

    print(
        f"\n[{run_index}/{total_runs}] profile={config.profile} "
        f"algo={algorithm} topo={topology} bw={config.bandwidth} "
        f"lat={config.latency} q={config.queue_size} t={config.sim_time} "
        f"p={effective_incoming_ratio} "
        f"hq={effective_qdisc_max_packets if algorithm == 'hybrid' else '-'} "
        f"hb={effective_backstop_packets if algorithm == 'hybrid' else '-'}"
    )
    code = run_command(command, cwd=ns3_path.parent, dry_run=dry_run)
    return (
        code,
        output_file,
        effective_incoming_ratio,
        effective_aggregate_ratio,
        effective_qdisc_max_packets,
        effective_backstop_packets,
    )


def load_master_rows(master_csv: Path) -> list[dict[str, str]]:
    rows: list[dict[str, str]] = []
    if not master_csv.exists():
        return rows

    with master_csv.open("r", newline="") as f:
        reader = csv.DictReader(f)
        for row in reader:
            rows.append(row)
    return rows


def generate_graphs(master_csv: Path, graphs_dir: Path) -> None:
    rows = load_master_rows(master_csv)
    if not rows:
        print("No rows in master CSV, skipping graph generation.")
        return

    try:
        import matplotlib

        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except Exception as exc:
        print(f"Matplotlib not available, skipping graph generation: {exc}")
        return

    graphs_dir.mkdir(parents=True, exist_ok=True)

    algos = sorted({normalize_algorithm_name(r["Algorithm"]) for r in rows})
    profiles = sorted({r["Profile"] for r in rows})
    topologies = sorted({int(r["Topology"]) for r in rows if r.get("Topology")})
    bandwidths = sorted(
        {int(r["Bandwidth(Mbps)"]) for r in rows if r.get("Bandwidth(Mbps)")}
    )
    latencies = sorted(
        {int(r["Latency(ms)"]) for r in rows if r.get("Latency(ms)")}
    )

    def mean_metric(algo: str, metric: str, profile: str | None = None) -> float:
        vals: list[float] = []
        for r in rows:
            if normalize_algorithm_name(r["Algorithm"]) != algo:
                continue
            if profile and r["Profile"] != profile:
                continue
            try:
                vals.append(float(r[metric]))
            except Exception:
                pass
        return sum(vals) / len(vals) if vals else 0.0

    def bar_metric(filename: str, metric: str, title: str, ylabel: str) -> None:
        x = list(range(len(algos)))
        y = [mean_metric(a, metric) for a in algos]
        plt.figure(figsize=(9, 5))
        plt.bar(x, y)
        plt.xticks(x, algos, rotation=20, ha="right")
        plt.title(title)
        plt.ylabel(ylabel)
        plt.tight_layout()
        plt.savefig(graphs_dir / filename, dpi=160)
        plt.close()

    bar_metric(
        "delay_by_algorithm.png",
        "AvgQueueDelay(ms)",
        "Average Queueing Delay by Algorithm",
        "Delay (ms)",
    )
    bar_metric(
        "throughput_by_algorithm.png",
        "AvgThroughput(Mbps)",
        "Average Throughput by Algorithm",
        "Throughput (Mbps)",
    )
    bar_metric(
        "loss_by_algorithm.png",
        "AvgLoss(%)",
        "Average Packet Loss by Algorithm",
        "Loss (%)",
    )

    if profiles:
        plt.figure(figsize=(10, 5))
        x = list(range(len(profiles)))
        width = 0.8 / max(len(algos), 1)
        for idx, algo in enumerate(algos):
            y = [mean_metric(algo, "AvgQueueDelay(ms)", p) for p in profiles]
            shifted = [v + (idx - len(algos) / 2.0) * width + width / 2 for v in x]
            plt.bar(shifted, y, width=width, label=algo)
        plt.xticks(x, profiles, rotation=20, ha="right")
        plt.ylabel("Delay (ms)")
        plt.title("Profile Comparison: Delay by Algorithm")
        plt.legend()
        plt.tight_layout()
        plt.savefig(graphs_dir / "profile_delay_comparison.png", dpi=160)
        plt.close()

    def line_metric_by_x(
        filename: str,
        metric: str,
        x_key: str,
        x_values: list[int],
        title: str,
        xlabel: str,
        ylabel: str,
    ) -> None:
        if not x_values:
            return
        plt.figure(figsize=(10, 5))
        for algo in algos:
            y_vals = []
            for x_val in x_values:
                vals: list[float] = []
                for r in rows:
                    if normalize_algorithm_name(r["Algorithm"]) != algo:
                        continue
                    try:
                        if int(r[x_key]) != x_val:
                            continue
                        vals.append(float(r[metric]))
                    except Exception:
                        pass
                y_vals.append(sum(vals) / len(vals) if vals else 0.0)
            plt.plot(x_values, y_vals, marker="o", label=algo)
        plt.title(title)
        plt.xlabel(xlabel)
        plt.ylabel(ylabel)
        plt.grid(alpha=0.3)
        plt.legend()
        plt.tight_layout()
        plt.savefig(graphs_dir / filename, dpi=160)
        plt.close()

    line_metric_by_x(
        "delay_vs_bandwidth_by_algorithm.png",
        "AvgQueueDelay(ms)",
        "Bandwidth(Mbps)",
        bandwidths,
        "Queueing Delay vs Bandwidth",
        "Bandwidth (Mbps)",
        "Delay (ms)",
    )
    line_metric_by_x(
        "delay_vs_latency_by_algorithm.png",
        "AvgQueueDelay(ms)",
        "Latency(ms)",
        latencies,
        "Queueing Delay vs Latency",
        "Latency (ms)",
        "Delay (ms)",
    )
    line_metric_by_x(
        "throughput_vs_bandwidth_by_algorithm.png",
        "AvgThroughput(Mbps)",
        "Bandwidth(Mbps)",
        bandwidths,
        "Throughput vs Bandwidth",
        "Bandwidth (Mbps)",
        "Throughput (Mbps)",
    )
    line_metric_by_x(
        "loss_vs_latency_by_algorithm.png",
        "AvgLoss(%)",
        "Latency(ms)",
        latencies,
        "Loss vs Latency",
        "Latency (ms)",
        "Loss (%)",
    )

    if topologies:
        plt.figure(figsize=(10, 5))
        x = list(range(len(topologies)))
        width = 0.8 / max(len(algos), 1)
        for idx, algo in enumerate(algos):
            y = []
            for topo in topologies:
                vals: list[float] = []
                for r in rows:
                    try:
                        if normalize_algorithm_name(r["Algorithm"]) != algo:
                            continue
                        if int(r["Topology"]) != topo:
                            continue
                        vals.append(float(r["AvgQueueDelay(ms)"]))
                    except Exception:
                        pass
                y.append(sum(vals) / len(vals) if vals else 0.0)
            shifted = [v + (idx - len(algos) / 2.0) * width + width / 2 for v in x]
            plt.bar(shifted, y, width=width, label=algo)
        plt.xticks(x, [f"T{t}" for t in topologies])
        plt.ylabel("Delay (ms)")
        plt.title("Delay by Topology and Algorithm")
        plt.legend()
        plt.tight_layout()
        plt.savefig(graphs_dir / "delay_by_topology_algorithm.png", dpi=160)
        plt.close()

    hybrid_t1 = []
    for r in rows:
        try:
            if normalize_algorithm_name(r["Algorithm"]) == "hybrid" and int(r["Topology"]) == 1:
                hybrid_t1.append(r)
        except Exception:
            pass

    if hybrid_t1:
        plt.figure(figsize=(8, 5))
        x_vals = []
        y_vals = []
        for r in hybrid_t1:
            try:
                x_vals.append(float(r["Latency(ms)"]))
                y_vals.append(float(r["AvgQueueDelay(ms)"]))
            except Exception:
                pass
        if x_vals and y_vals:
            plt.scatter(x_vals, y_vals, alpha=0.8)
            plt.xlabel("Latency (ms)")
            plt.ylabel("Delay (ms)")
            plt.title("Hybrid T1: Delay vs Latency (Blow-up Diagnostic)")
            plt.grid(alpha=0.3)
            plt.tight_layout()
            plt.savefig(graphs_dir / "hybrid_t1_delay_scatter.png", dpi=160)
            plt.close()

    print(f"Graphs written to: {graphs_dir}")


def write_algorithm_review(master_csv: Path, review_file: Path) -> None:
    rows = load_master_rows(master_csv)
    if not rows:
        review_file.write_text("No experiment rows found.\n")
        return

    algos = sorted({normalize_algorithm_name(r["Algorithm"]) for r in rows})

    def metric_mean(algo: str, key: str) -> float:
        vals: list[float] = []
        for r in rows:
            if normalize_algorithm_name(r["Algorithm"]) != algo:
                continue
            try:
                vals.append(float(r[key]))
            except Exception:
                pass
        return sum(vals) / len(vals) if vals else 0.0

    lines: list[str] = []
    lines.append("# Short Algorithm Review")
    lines.append("")
    lines.append("## Scope")
    lines.append(f"- Total runs: {len(rows)}")
    lines.append(f"- Algorithms: {', '.join(algos)}")
    lines.append("")
    lines.append("## Mean Metrics")
    lines.append("- Lower delay/loss is better; higher throughput/fairness is better.")
    lines.append("")
    lines.append("| Algorithm | Delay (ms) | Throughput (Mbps) | Loss (%) | Fairness |")
    lines.append("|---|---:|---:|---:|---:|")
    for algo in algos:
        d = metric_mean(algo, "AvgQueueDelay(ms)")
        t = metric_mean(algo, "AvgThroughput(Mbps)")
        l = metric_mean(algo, "AvgLoss(%)")
        f = metric_mean(algo, "FairnessIndex")
        lines.append(f"| {algo} | {d:.3f} | {t:.3f} | {l:.3f} | {f:.3f} |")

    lines.append("")
    lines.append("## Notes")
    lines.append("- Use profile-specific slices before claiming universal winner.")
    lines.append("- Validate with both Topology 2 and 3 for fairness-sensitive claims.")

    review_file.write_text("\n".join(lines))


def interactive_override(args: argparse.Namespace) -> None:
    print("Interactive mode enabled.")
    print("Available profiles:")
    for name, payload in PROFILE_LIBRARY.items():
        print(f"- {name}: {payload['description']}")

    profiles = input("Profiles (comma list, blank=balanced): ").strip()
    if profiles:
        args.profiles = parse_string_list(profiles)

    out_dir = input("Output directory (blank keeps default): ").strip()
    if out_dir:
        args.output_dir = out_dir

    algos = input("Algorithms (comma list, blank=all): ").strip()
    if algos:
        args.algorithms = parse_string_list(algos)

    topos = input("Topologies (comma list from 1,2,3; blank=1,2,3): ").strip()
    if topos:
        args.topologies = parse_int_list(topos)

    t1 = input("Override incoming pressure ratio T1 (blank=profile default): ").strip()
    if t1:
        args.incoming_pressure_ratio_t1 = int(t1)

    t2 = input("Override incoming pressure ratio T2 (blank=profile default): ").strip()
    if t2:
        args.incoming_pressure_ratio_t2 = int(t2)

    t3 = input("Override incoming pressure ratio T3 (blank=profile default): ").strip()
    if t3:
        args.incoming_pressure_ratio_t3 = int(t3)

    agg_t3 = input("Override aggregate pressure ratio T3 (blank=profile default): ").strip()
    if agg_t3:
        args.aggregate_pressure_ratio_t3 = int(agg_t3)


def main() -> int:
    """Entry point for sweep execution.

    Reading order for fastest understanding:
    1) CLI definitions (parser.add_argument)
    2) validation checks
    3) run loop over configs/algorithms/topologies
    4) run_single() call and append_master_row(...)
    """
    parser = argparse.ArgumentParser(
        description="Unified AQM runner: profiles, CSV aggregation, and graphs"
    )
    parser.add_argument("--ns3-path", default="./ns3", help="Path to ns-3 launcher")
    parser.add_argument(
        "--algorithms",
        type=parse_string_list,
        default=["hybrid", "red", "codel", "pie", "droptail"],
        help="Comma-separated algorithms",
    )
    parser.add_argument(
        "--topologies",
        type=parse_int_list,
        default=[1, 2, 3],
        help="Comma-separated topology IDs",
    )
    parser.add_argument(
        "--profiles",
        type=parse_string_list,
        default=["balanced"],
        help="Scenario profiles: balanced,high-stress,low-rtt,high-rtt",
    )
    parser.add_argument("--bandwidths", type=parse_int_list, default=None)
    parser.add_argument("--latencies", type=parse_int_list, default=None)
    parser.add_argument("--queue-sizes", type=parse_int_list, default=None)
    parser.add_argument("--sim-times", type=parse_float_list, default=None)
    parser.add_argument(
        "--incoming-pressure-ratio-t1",
        type=int,
        default=None,
        help="Override incoming pressure ratio for topology 1 (default comes from profile)",
    )
    parser.add_argument(
        "--incoming-pressure-ratio-t2",
        type=int,
        default=None,
        help="Override incoming pressure ratio for topology 2 (default comes from profile)",
    )
    parser.add_argument(
        "--incoming-pressure-ratio-t3",
        type=int,
        default=None,
        help="Override incoming pressure ratio for topology 3 (default comes from profile)",
    )
    parser.add_argument(
        "--aggregate-pressure-ratio-t3",
        type=int,
        default=None,
        help="Override aggregate pressure ratio for topology 3 (default comes from profile)",
    )
    parser.add_argument(
        "--hybrid-t1-pressure-cap",
        type=int,
        default=None,
        help="Optional cap for Hybrid topology-1 incoming pressure ratio to reduce delay blow-ups",
    )
    parser.add_argument(
        "--hybrid-qdisc-max-size-packets",
        type=int,
        default=None,
        help="Hybrid-only queue-disc hard limit in packets; default uses --queue-sizes value",
    )
    parser.add_argument(
        "--hybrid-backstop-packets",
        type=int,
        default=None,
        help="Hybrid-only QueueBackstop packets; default computed from --hybrid-backstop-ratio",
    )
    parser.add_argument(
        "--hybrid-backstop-ratio",
        type=float,
        default=0.8,
        help="Hybrid-only QueueBackstop ratio of queue-disc max size when packets override is not set",
    )
    parser.add_argument(
        "--hybrid-target-delay-ms",
        type=float,
        default=5.0,
        help="Hybrid-only TargetDelay in ms",
    )
    parser.add_argument(
        "--hybrid-max-delay-ms",
        type=float,
        default=20.0,
        help="Hybrid-only MaxDelay in ms",
    )
    parser.add_argument(
        "--hybrid-kp",
        type=float,
        default=0.5,
        help="Hybrid-only PI proportional gain",
    )
    parser.add_argument(
        "--hybrid-ki",
        type=float,
        default=0.1,
        help="Hybrid-only PI integral gain",
    )
    parser.add_argument(
        "--hybrid-update-interval-ms",
        type=float,
        default=3.0,
        help="Hybrid-only PI update interval in ms",
    )
    parser.add_argument(
        "--hybrid-observation-window-ms",
        type=float,
        default=50.0,
        help="Hybrid-only observation window in ms",
    )
    parser.add_argument(
        "--hybrid-device-queue-size-packets",
        type=int,
        default=1,
        help="Hybrid-only bottleneck NetDevice queue MaxSize in packets",
    )
    parser.add_argument(
        "--access-delay-ms",
        type=float,
        default=2.0,
        help="Access-link propagation delay in ms (all topologies)",
    )
    parser.add_argument(
        "--medium-delay-ms",
        type=float,
        default=5.0,
        help="Aggregate-link propagation delay in ms (topology 3)",
    )
    parser.add_argument(
        "--flow2-start-time",
        type=float,
        default=0.0,
        help="Flow 2 application start time in seconds (topology 2/3)",
    )
    parser.add_argument(
        "--flow3-start-time",
        type=float,
        default=0.0,
        help="Flow 3 application start time in seconds (topology 3)",
    )
    parser.add_argument(
        "--output-dir",
        default=f"experiment_results/run_{datetime.now().strftime('%Y%m%d_%H%M%S')}",
        help="Output directory for all artifacts",
    )
    parser.add_argument("--interactive", action="store_true", help="Prompt for user input")
    parser.add_argument("--skip-build", action="store_true", help="Skip initial build")
    parser.add_argument("--skip-graphs", action="store_true", help="Skip graph generation")
    parser.add_argument("--clean-output", action="store_true", help="Delete output dir first")
    parser.add_argument("--dry-run", action="store_true", help="Print commands only")
    parser.add_argument("--stop-on-error", action="store_true", help="Stop on first failure")
    args = parser.parse_args()

    if args.interactive:
        interactive_override(args)

    algorithms = [a.lower() for a in args.algorithms]
    invalid_algos = [a for a in algorithms if a not in VALID_ALGOS]
    if invalid_algos:
        print(f"Invalid algorithms: {invalid_algos}", file=sys.stderr)
        print(f"Allowed: {', '.join(VALID_ALGOS)}", file=sys.stderr)
        return 2

    invalid_topos = [t for t in args.topologies if t not in VALID_TOPOS]
    if invalid_topos:
        print(f"Invalid topologies: {invalid_topos}. Allowed: 1,2,3", file=sys.stderr)
        return 2

    override_pressure_values = [
        args.incoming_pressure_ratio_t1,
        args.incoming_pressure_ratio_t2,
        args.incoming_pressure_ratio_t3,
        args.aggregate_pressure_ratio_t3,
    ]
    if any(v is not None and v <= 0 for v in override_pressure_values):
        print("Pressure ratio knobs must be positive integers.", file=sys.stderr)
        return 2

    if args.hybrid_t1_pressure_cap is not None and args.hybrid_t1_pressure_cap <= 0:
        print("--hybrid-t1-pressure-cap must be a positive integer.", file=sys.stderr)
        return 2

    if args.hybrid_qdisc_max_size_packets is not None and args.hybrid_qdisc_max_size_packets <= 0:
        print("--hybrid-qdisc-max-size-packets must be a positive integer.", file=sys.stderr)
        return 2

    if args.hybrid_backstop_packets is not None and args.hybrid_backstop_packets <= 0:
        print("--hybrid-backstop-packets must be a positive integer.", file=sys.stderr)
        return 2

    if args.hybrid_backstop_ratio <= 0.0 or args.hybrid_backstop_ratio >= 1.0:
        print("--hybrid-backstop-ratio must be in (0, 1).", file=sys.stderr)
        return 2

    hybrid_positive_floats = [
        args.hybrid_target_delay_ms,
        args.hybrid_max_delay_ms,
        args.hybrid_update_interval_ms,
        args.hybrid_observation_window_ms,
    ]
    if any(v <= 0.0 for v in hybrid_positive_floats):
        print("Hybrid delay/window knobs must be > 0.", file=sys.stderr)
        return 2

    hybrid_non_negative = [args.hybrid_kp, args.hybrid_ki]
    if any(v < 0.0 for v in hybrid_non_negative):
        print("Hybrid gains --hybrid-kp and --hybrid-ki must be >= 0.", file=sys.stderr)
        return 2

    if args.hybrid_device_queue_size_packets <= 0:
        print("--hybrid-device-queue-size-packets must be a positive integer.", file=sys.stderr)
        return 2

    if args.access_delay_ms <= 0.0:
        print("--access-delay-ms must be > 0.", file=sys.stderr)
        return 2

    if args.medium_delay_ms <= 0.0:
        print("--medium-delay-ms must be > 0.", file=sys.stderr)
        return 2

    if args.flow2_start_time < 0.0:
        print("--flow2-start-time must be >= 0.", file=sys.stderr)
        return 2

    if args.flow3_start_time < 0.0:
        print("--flow3-start-time must be >= 0.", file=sys.stderr)
        return 2

    ns3_path = Path(args.ns3_path).resolve()
    if not ns3_path.exists():
        print(f"ns-3 launcher not found: {ns3_path}", file=sys.stderr)
        return 2

    output_dir = Path(args.output_dir).resolve()
    raw_dir = output_dir / "raw"
    graphs_dir = output_dir / "graphs"
    master_csv = output_dir / "all_results.csv"
    review_file = output_dir / "algorithm_review.md"

    if args.clean_output and output_dir.exists():
        shutil.rmtree(output_dir)

    output_dir.mkdir(parents=True, exist_ok=True)
    raw_dir.mkdir(parents=True, exist_ok=True)

    custom_override = all(
        v is not None for v in (args.bandwidths, args.latencies, args.queue_sizes, args.sim_times)
    )
    if custom_override:
        configs = build_configs_custom(args)
    else:
        bad_profiles = [p for p in args.profiles if p not in PROFILE_LIBRARY]
        if bad_profiles:
            print(f"Invalid profiles: {bad_profiles}", file=sys.stderr)
            print(f"Allowed: {', '.join(PROFILE_LIBRARY.keys())}", file=sys.stderr)
            return 2
        configs = build_configs_from_profiles(args.profiles, args)

    if not configs:
        print("No configurations to run.", file=sys.stderr)
        return 2

    if not args.skip_build:
        code = build_once(ns3_path, args.dry_run)
        if code != 0:
            print("Build failed. Fix compile issues or pass --skip-build.", file=sys.stderr)
            return code

    write_master_header(master_csv)

    total_runs = len(configs) * len(algorithms) * len(args.topologies)
    print(
        f"Running {total_runs} simulations "
        f"({len(configs)} configs x {len(algorithms)} algorithms x {len(args.topologies)} topologies)"
    )

    failures = 0
    run_id = 0
    # Main sweep loop:
    # each iteration below corresponds to one ns-3 invocation.
    for config in configs:
        for algorithm in algorithms:
            for topology in args.topologies:
                run_id += 1
                (
                    code,
                    output_file,
                    effective_incoming_ratio,
                    effective_aggregate_ratio,
                    effective_qdisc_max_packets,
                    effective_backstop_packets,
                ) = run_single(
                    ns3_path=ns3_path,
                    algorithm=algorithm,
                    topology=topology,
                    config=config,
                    hybrid_t1_pressure_cap=args.hybrid_t1_pressure_cap,
                    hybrid_qdisc_max_size_packets=args.hybrid_qdisc_max_size_packets,
                    hybrid_backstop_packets=args.hybrid_backstop_packets,
                    hybrid_backstop_ratio=args.hybrid_backstop_ratio,
                    hybrid_target_delay_ms=args.hybrid_target_delay_ms,
                    hybrid_max_delay_ms=args.hybrid_max_delay_ms,
                    hybrid_kp=args.hybrid_kp,
                    hybrid_ki=args.hybrid_ki,
                    hybrid_update_interval_ms=args.hybrid_update_interval_ms,
                    hybrid_observation_window_ms=args.hybrid_observation_window_ms,
                    hybrid_device_queue_size_packets=args.hybrid_device_queue_size_packets,
                    access_delay_ms=args.access_delay_ms,
                    medium_delay_ms=args.medium_delay_ms,
                    flow2_start_time=args.flow2_start_time,
                    flow3_start_time=args.flow3_start_time,
                    raw_dir=raw_dir,
                    run_index=run_id,
                    total_runs=total_runs,
                    dry_run=args.dry_run,
                )
                if code != 0:
                    failures += 1
                    print(
                        f"Run failed: profile={config.profile} algo={algorithm} topo={topology} exit={code}",
                        file=sys.stderr,
                    )
                    if args.stop_on_error:
                        print("Stopping because --stop-on-error is set.", file=sys.stderr)
                        return code
                    continue

                if args.dry_run:
                    continue

                row = get_last_result_row(output_file)
                if row is None:
                    failures += 1
                    print(f"No output row found in {output_file}", file=sys.stderr)
                    continue

                # This row is the normalized master record used by analysis/graphs.
                append_master_row(
                    master_csv,
                    [
                        run_id,
                        config.profile,
                        row.get("Algorithm", algorithm),
                        row.get("Topology", topology),
                        row.get("Bandwidth(Mbps)", config.bandwidth),
                        row.get("Latency(ms)", config.latency),
                        row.get("QueueSize(packets)", config.queue_size),
                        config.sim_time,
                        config.incoming_pressure_ratio_t1,
                        config.incoming_pressure_ratio_t2,
                        config.incoming_pressure_ratio_t3,
                        config.aggregate_pressure_ratio_t3,
                        effective_incoming_ratio,
                        effective_aggregate_ratio,
                        effective_qdisc_max_packets if algorithm == "hybrid" else "",
                        effective_backstop_packets if algorithm == "hybrid" else "",
                        args.hybrid_target_delay_ms if algorithm == "hybrid" else "",
                        args.hybrid_max_delay_ms if algorithm == "hybrid" else "",
                        args.hybrid_kp if algorithm == "hybrid" else "",
                        args.hybrid_ki if algorithm == "hybrid" else "",
                        args.hybrid_update_interval_ms if algorithm == "hybrid" else "",
                        args.hybrid_observation_window_ms if algorithm == "hybrid" else "",
                        args.hybrid_device_queue_size_packets if algorithm == "hybrid" else "",
                        args.access_delay_ms,
                        args.medium_delay_ms if int(topology) == 3 else "",
                        args.flow2_start_time if int(topology) >= 2 else "",
                        args.flow3_start_time if int(topology) == 3 else "",
                        row.get("AvgQueueDelay(ms)", ""),
                        row.get("AvgThroughput(Mbps)", ""),
                        row.get("AvgLoss(%)", ""),
                        row.get("FairnessIndex", ""),
                        str(output_file),
                    ],
                )

    if not args.dry_run:
        write_algorithm_review(master_csv, review_file)
        print(f"Master CSV written to: {master_csv}")
        print(f"Algorithm review written to: {review_file}")

        if not args.skip_graphs:
            generate_graphs(master_csv, graphs_dir)

    if failures:
        print(f"Completed with {failures} failed runs.", file=sys.stderr)
        return 1

    print("All runs completed successfully.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
