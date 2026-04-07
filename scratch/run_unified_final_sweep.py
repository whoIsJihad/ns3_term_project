#!/usr/bin/env python3
"""
EASY GUIDE: What does this script do?

This script helps you run a bunch of network simulations (wired and wireless) automatically.

What it does:
- Runs lots of experiments for you (so you don't have to do them one by one)
- Changes important values like number of nodes, flows, traffic rate, and speed (for wireless)
- Saves all results in one place (CSV file and logs)
- Makes plots and a report for you

What values does it use to run things? (You can change these with command-line options)
- Which algorithms to test (wired and wireless)
- How many nodes, flows, traffic rates, and speeds to try
- Packet size, queue size, bandwidth, delays, area size, etc.
- Where to save results (default: experiment_result_final)
- How long to let each run go before stopping (timeout)

If you want to see all the options and their default values, look for the `parse_args()` function below.

The main function that actually runs each experiment is called `run_one()`.
"""

from __future__ import annotations

import argparse
import csv
import hashlib
import re
import shutil
import subprocess
import sys
import time
from dataclasses import dataclass
from datetime import datetime, timezone
from pathlib import Path
from typing import Any

try:
    import pandas as pd
    import matplotlib.pyplot as plt
except ImportError as exc:  # pragma: no cover
    pd = None
    plt = None
    IMPORT_ERROR = exc
else:
    IMPORT_ERROR = None


CSV_COLUMNS = [
    "RunId",
    "RunKey",
    "RunStartedAtUtc",
    "RunFinishedAtUtc",
    "RunDurationSec",
    "Command",
    "Status",
    "NetworkType",
    "Algorithm",
    "Topology",
    "VariedParameter",
    "VariedValue",
    "BonusMode",
    "RngRun",
    "nNodes",
    "nFlows",
    "packetsPerSecond",
    "nodeSpeed_mps",
    "Throughput_Mbps",
    "Delay_ms",
    "PDR_pct",
    "DropRatio_pct",
    "EnergyConsumed_J",
    "StdoutLog",
    "StderrLog",
    "ReturnCode",
]


METRIC_SPECS = {
    "Throughput_Mbps": ("Network Throughput", "Throughput (Mbps)"),
    "Delay_ms": ("End-to-End Delay", "Delay (ms)"),
    "PDR_pct": ("Packet Delivery Ratio", "PDR (%)"),
    "DropRatio_pct": ("Packet Drop Ratio", "Drop Ratio (%)"),
    "EnergyConsumed_J": ("Energy Consumption", "Energy (J)"),
}


@dataclass(frozen=True)
class SweepConfig:
    nNodes: int
    nFlows: int
    packetsPerSecond: int
    nodeSpeed: int


def parse_list_int(text: str) -> list[int]:
    return [int(v.strip()) for v in text.split(",") if v.strip()]


def parse_list_str(text: str) -> list[str]:
    return [v.strip().lower() for v in text.split(",") if v.strip()]


def make_timestamped_output_dir(output_root: str, run_name: str) -> Path:
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    safe_run_name = safe_name(run_name).strip("._-")
    if not safe_run_name:
        safe_run_name = "run"
    return (Path(output_root) / f"{safe_run_name}_{timestamp}").resolve()


def ensure_dependencies() -> None:
    if IMPORT_ERROR is not None:
        raise RuntimeError(
            "Missing dependency for plotting/reporting. Install with: "
            "pip install pandas matplotlib"
        ) from IMPORT_ERROR


def safe_name(text: str) -> str:
    return re.sub(r"[^a-zA-Z0-9_.-]+", "_", text)


def run_command(cmd: list[str], cwd: Path, timeout: int = 1800) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        cmd,
        cwd=str(cwd),
        capture_output=True,
        text=True,
        timeout=timeout,
        check=False,
    )


def build_run_key(
    network: str,
    algorithm: str,
    varied_parameter: str,
    varied_value: int,
    ns3_arg: str,
    bonus_mode: str,
) -> str:
    key_material = f"{network}|{algorithm}|{varied_parameter}|{varied_value}|{bonus_mode}|{ns3_arg}"
    return hashlib.sha1(key_material.encode("utf-8")).hexdigest()


def load_existing_rows(csv_path: Path) -> list[dict[str, Any]]:
    if not csv_path.exists():
        return []

    with csv_path.open("r", newline="") as f:
        reader = csv.DictReader(f)
        return [dict(row) for row in reader]


def get_next_run_id(existing_rows: list[dict[str, Any]]) -> int:
    max_id = 0
    for row in existing_rows:
        try:
            max_id = max(max_id, int(row.get("RunId", 0)))
        except ValueError:
            continue
    return max_id + 1


def existing_success_keys(existing_rows: list[dict[str, Any]]) -> set[str]:
    keys: set[str] = set()
    for row in existing_rows:
        if row.get("Status") != "ok":
            continue
        key = row.get("RunKey", "").strip()
        if key:
            keys.add(key)
    return keys


def parse_csv_result(stdout: str) -> dict[str, Any] | None:
    # Expected line format:
    # CSV_RESULT,<network>,<algorithm>,<nNodes>,<nFlows>,<pps>,<speed>,<throughput>,<delay>,<pdr>,<drop>,<energy>
    lines = [line.strip() for line in stdout.splitlines() if line.strip()]
    for line in reversed(lines):
        if not line.startswith("CSV_RESULT,"):
            continue
        parts = line.split(",")
        if len(parts) != 12:
            continue
        try:
            return {
                "NetworkType": parts[1],
                "Algorithm": parts[2],
                "nNodes": int(parts[3]),
                "nFlows": int(parts[4]),
                "packetsPerSecond": int(parts[5]),
                "nodeSpeed_mps": float(parts[6]),
                "Throughput_Mbps": float(parts[7]),
                "Delay_ms": float(parts[8]),
                "PDR_pct": float(parts[9]),
                "DropRatio_pct": float(parts[10]),
                "EnergyConsumed_J": float(parts[11]),
            }
        except ValueError:
            continue
    return None


def build_ns3_argument(network: str, algorithm: str, cfg: SweepConfig, args: argparse.Namespace) -> str:
    """
    Construct the command-line arguments for the ns-3 simulation based on the current configuration.
    Uses both sweep values (from cfg) and static args (from argparse.Namespace).
    Returns the argument string to be passed to ns-3.
    """
    aqm_flags = (
        f"--aqmRedMinThRatio={args.aqm_red_min_th_ratio} "
        f"--aqmRedMaxThRatio={args.aqm_red_max_th_ratio} "
        f"--aqmRedQW={args.aqm_red_qw} "
        f"--aqmRedLinkBandwidthMbps={args.aqm_red_link_bandwidth_mbps} "
        f"--aqmRedLinkDelayMs={args.aqm_red_link_delay_ms} "
        f"--aqmCodelTargetMs={args.aqm_codel_target_ms} "
        f"--aqmCodelIntervalMs={args.aqm_codel_interval_ms} "
        f"--aqmPieQueueDelayReferenceMs={args.aqm_pie_queue_delay_reference_ms} "
        f"--aqmPieTupdateMs={args.aqm_pie_tupdate_ms} "
        f"--aqmPieA={args.aqm_pie_a} "
        f"--aqmPieB={args.aqm_pie_b} "
        f"--aqmHybridTargetDelayMs={args.aqm_hybrid_target_delay_ms} "
        f"--aqmHybridMaxDelayMs={args.aqm_hybrid_max_delay_ms} "
        f"--aqmHybridKp={args.aqm_hybrid_kp} "
        f"--aqmHybridKi={args.aqm_hybrid_ki} "
        f"--aqmHybridUpdateIntervalMs={args.aqm_hybrid_update_interval_ms} "
        f"--aqmHybridObservationWindowMs={args.aqm_hybrid_observation_window_ms} "
        f"--aqmHybridBackstopRatio={args.aqm_hybrid_backstop_ratio}"
    )

    if network == "wired":
        return (
            f"scratch/wired_topology3_unified "
            f"--algorithm={algorithm} "
            f"--nNodes={cfg.nNodes} "
            f"--nFlows={cfg.nFlows} "
            f"--packetsPerSecond={cfg.packetsPerSecond} "
            f"--packetSize={args.packet_size} "
            f"--queueSizePackets={args.wired_queue_packets} "
            f"--bandwidth={args.wired_bottleneck_mbps} "
            f"--incomingPressureRatio={args.wired_incoming_ratio} "
            f"--aggregatePressureRatio={args.wired_aggregate_ratio} "
            f"--accessDelayMs={args.wired_access_delay_ms} "
            f"--mediumDelayMs={args.wired_medium_delay_ms} "
            f"--latency={args.wired_bottleneck_delay_ms} "
            f"--appStartTime={args.app_start_time} "
            f"--appStopTime={args.app_stop_time} "
            f"--simStopTime={args.sim_stop_time} "
            f"--RngRun={args._current_rng_run} "
            f"{aqm_flags}"
        )

    return (
        f"scratch/wifi_mobile_unified "
        f"--algorithm={algorithm} "
        f"--nNodes={cfg.nNodes} "
        f"--nFlows={cfg.nFlows} "
        f"--packetsPerSecond={cfg.packetsPerSecond} "
        f"--packetSize={args.packet_size} "
        f"--queueSizePackets={args.wireless_queue_packets} "
        f"--singleBottleneck={1 if args.wireless_single_bottleneck else 0} "
        f"--hotspotNode={args.wireless_hotspot_node} "
        f"--bottleneckReceiver={args.wireless_bottleneck_receiver} "
        f"--nodeSpeed={cfg.nodeSpeed} "
        f"--pauseTime={args.wireless_pause_time} "
        f"--areaSize={args.wireless_area_size} "
        f"--maxRangeFactor={args.wireless_max_range_factor} "
        f"--appStartTime={args.app_start_time} "
        f"--appStopTime={args.app_stop_time} "
        f"--simStopTime={args.sim_stop_time} "
        f"--aodvActiveRouteTimeoutS={args.wireless_aodv_active_route_timeout_s} "
        f"--aodvRreqRetries={args.wireless_aodv_rreq_retries} "
        f"--initialEnergyJ={args.wireless_initial_energy_j} "
        f"--RngRun={args._current_rng_run} "
        f"{aqm_flags}"
    )


def run_one(
    run_id: int,
    run_key: str,
    network: str,
    algorithm: str,
    varied_parameter: str,
    varied_value: int,
    bonus_mode: str,
    rng_run: int,
    cfg: SweepConfig,
    args: argparse.Namespace,
    ns3_path: Path,
    raw_dir: Path,
    ns3_arg: str,
) -> dict[str, Any]:
    """
    Run a single ns-3 simulation with the specified configuration.

    Parameters used to run the script (from sweep and args):
        - network: "wired" or "wireless"
        - algorithm: AQM/queue algorithm (e.g., hybrid, red, codel, pie, droptail)
        - varied_parameter: which parameter is being swept (nNodes, nFlows, packetsPerSecond, nodeSpeed)
        - varied_value: value for the swept parameter
        - cfg: SweepConfig object with nNodes, nFlows, packetsPerSecond, nodeSpeed
        - args: argparse.Namespace with all CLI arguments (see parse_args())
        - ns3_path: path to ns-3 launcher
        - raw_dir: directory to store raw logs

    The actual command line for ns-3 is constructed in build_ns3_argument(),
    using both sweep values and static args (e.g., queue sizes, delays, etc.).
    """
    cmd = [str(ns3_path), "run", ns3_arg]
    command_text = " ".join(cmd)

    tag = safe_name(f"{run_id}_{network}_{algorithm}_{varied_parameter}_{varied_value}")
    stdout_log = raw_dir / f"{tag}.stdout.log"
    stderr_log = raw_dir / f"{tag}.stderr.log"

    print(
        f"[{run_id}] {network}/{algorithm} {varied_parameter}={varied_value} "
        f"mode={bonus_mode} RngRun={rng_run}"
    )
    print(f"$ {command_text}")

    started_at = datetime.now(timezone.utc)
    start_perf = time.perf_counter()
    proc = run_command(cmd, cwd=ns3_path.parent, timeout=args.run_timeout_sec)
    finished_at = datetime.now(timezone.utc)
    duration_sec = time.perf_counter() - start_perf
    stdout_log.write_text(proc.stdout)
    stderr_log.write_text(proc.stderr)

    parsed = parse_csv_result(proc.stdout)

    row: dict[str, Any] = {
        "RunId": run_id,
        "RunKey": run_key,
        "RunStartedAtUtc": started_at.isoformat(),
        "RunFinishedAtUtc": finished_at.isoformat(),
        "RunDurationSec": f"{duration_sec:.3f}",
        "Command": command_text,
        "Status": "ok" if proc.returncode == 0 and parsed is not None else "failed",
        "NetworkType": network,
        "Algorithm": algorithm,
        "Topology": "topology3_unified" if network == "wired" else "wifi_mobile",
        "VariedParameter": varied_parameter,
        "VariedValue": varied_value,
        "BonusMode": bonus_mode,
        "RngRun": rng_run,
        "nNodes": cfg.nNodes,
        "nFlows": cfg.nFlows,
        "packetsPerSecond": cfg.packetsPerSecond,
        "nodeSpeed_mps": cfg.nodeSpeed if network == "wireless" else 0,
        "Throughput_Mbps": "",
        "Delay_ms": "",
        "PDR_pct": "",
        "DropRatio_pct": "",
        "EnergyConsumed_J": "",
        "StdoutLog": str(stdout_log),
        "StderrLog": str(stderr_log),
        "ReturnCode": proc.returncode,
    }

    if parsed is not None:
        row.update(parsed)

    if proc.returncode != 0:
        print(f"  ERROR: return code {proc.returncode}")
        if proc.stderr.strip():
            print(f"  stderr tail: {proc.stderr.strip().splitlines()[-1]}")

    if parsed is None:
        print("  WARNING: CSV_RESULT line was not found in stdout.")

    return row


def write_results_csv(rows: list[dict[str, Any]], csv_path: Path) -> None:
    with csv_path.open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=CSV_COLUMNS, extrasaction="ignore")
        writer.writeheader()
        writer.writerows(rows)


def select_strict_slice(
    df: Any,
    varied_parameter: str,
) -> tuple[dict[str, Any], int, int] | tuple[None, int, int]:
    sweep_col_by_param = {
        "nNodes": "nNodes",
        "nFlows": "nFlows",
        "packetsPerSecond": "packetsPerSecond",
        "nodeSpeed": "nodeSpeed_mps",
    }
    varied_col = sweep_col_by_param[varied_parameter]
    fixed_cols = ["nNodes", "nFlows", "packetsPerSecond", "nodeSpeed_mps"]
    fixed_cols = [c for c in fixed_cols if c != varied_col]

    if df.empty:
        return None, 0, 0

    grouped = (
        df.groupby(fixed_cols)
        .agg(num_points=("VariedValue", "nunique"), n_rows=("VariedValue", "size"))
        .reset_index()
    )
    if grouped.empty:
        return None, 0, 0

    best = grouped.sort_values(["num_points", "n_rows"], ascending=[False, False]).iloc[0]
    fixed_values = {col: best[col] for col in fixed_cols}
    return fixed_values, int(best["num_points"]), int(best["n_rows"])


def apply_strict_slice(df: Any, fixed_values: dict[str, Any]) -> Any:
    out = df
    for col, value in fixed_values.items():
        out = out[out[col] == value]
    return out


def generate_plots(master_csv: Path, plots_dir: Path) -> list[str]:
    ensure_dependencies()

    df = pd.read_csv(master_csv)
    df_ok = df[df["Status"] == "ok"].copy()
    if "BonusMode" in df_ok.columns:
        mode_series = df_ok["BonusMode"].fillna("normal")
        normal_rows = df_ok[mode_series == "normal"]
        if not normal_rows.empty:
            df_ok = normal_rows.copy()
    if df_ok.empty:
        print("No successful rows found. Skipping plots.")
        return []

    for col in [
        "VariedValue",
        "Throughput_Mbps",
        "Delay_ms",
        "PDR_pct",
        "DropRatio_pct",
        "EnergyConsumed_J",
        "nodeSpeed_mps",
    ]:
        df_ok[col] = pd.to_numeric(df_ok[col], errors="coerce")

    plots_dir.mkdir(parents=True, exist_ok=True)
    generated: list[str] = []
    slice_metadata: list[dict[str, Any]] = []

    varied_parameters = ["nNodes", "nFlows", "packetsPerSecond", "nodeSpeed"]

    for varied_parameter in varied_parameters:
        subset = df_ok[df_ok["VariedParameter"] == varied_parameter].copy()
        if subset.empty:
            continue

        network_slice_map: dict[str, dict[str, Any]] = {}
        for network, net_grp in subset.groupby("NetworkType"):
            fixed_values, num_points, n_rows = select_strict_slice(net_grp, varied_parameter)
            if fixed_values is None:
                continue
            network_slice_map[network] = fixed_values
            meta = {
                "VariedParameter": varied_parameter,
                "NetworkType": network,
                "Algorithm": "*",
                "SelectedPoints": num_points,
                "SelectedRows": n_rows,
            }
            meta.update(fixed_values)
            slice_metadata.append(meta)

        for metric, (title, ylabel) in METRIC_SPECS.items():
            metric_subset = subset.copy()

            # Energy is only meaningful for wireless runs.
            if metric == "EnergyConsumed_J":
                metric_subset = metric_subset[metric_subset["NetworkType"] == "wireless"]

            metric_subset = metric_subset.dropna(subset=[metric, "VariedValue"])
            if metric_subset.empty:
                continue

            plt.figure(figsize=(10, 6))
            for (network, algorithm), grp in metric_subset.groupby(["NetworkType", "Algorithm"]):
                fixed_values = network_slice_map.get(network)
                if fixed_values is None:
                    continue

                grp = apply_strict_slice(grp, fixed_values)
                if grp.empty:
                    continue

                agg = grp.groupby("VariedValue", as_index=False)[metric].mean().sort_values("VariedValue")
                if agg.empty:
                    continue
                label = f"{network}-{algorithm}"
                marker = "o" if network == "wired" else "s"
                plt.plot(agg["VariedValue"], agg[metric], marker=marker, linewidth=2, label=label)

            x_label_map = {
                "nNodes": "Nodes",
                "nFlows": "Flows",
                "packetsPerSecond": "Traffic Rate (packets/s)",
                "nodeSpeed": "Node Speed (m/s)",
            }
            plt.title(f"{title} vs {x_label_map[varied_parameter]}")
            plt.xlabel(x_label_map[varied_parameter])
            plt.ylabel(ylabel)
            plt.grid(alpha=0.3)
            plt.legend()
            plt.tight_layout()

            file_name = f"{metric}_vs_{varied_parameter}.png"
            out_file = plots_dir / file_name
            plt.savefig(out_file, dpi=170)
            plt.close()
            generated.append(str(out_file))

    if slice_metadata:
        metadata_path = plots_dir / "strict_slice_metadata.csv"
        fieldnames = [
            "VariedParameter",
            "NetworkType",
            "Algorithm",
            "SelectedPoints",
            "SelectedRows",
            "nNodes",
            "nFlows",
            "packetsPerSecond",
            "nodeSpeed_mps",
        ]
        with metadata_path.open("w", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=fieldnames)
            writer.writeheader()
            for row in slice_metadata:
                writer.writerow(row)
        generated.append(str(metadata_path))

    print(f"Generated {len(generated)} plot(s) in {plots_dir}")
    return generated


def export_graph_values(master_csv: Path, out_md: Path, out_csv: Path) -> None:
    """Export per-plot raw values for all metric-vs-parameter images.

    Produces:
    - a machine-readable long CSV
    - a human-readable markdown summary
    """
    ensure_dependencies()

    df = pd.read_csv(master_csv)
    df_ok = df[df["Status"] == "ok"].copy()
    if "BonusMode" in df_ok.columns:
        mode_series = df_ok["BonusMode"].fillna("normal")
        normal_rows = df_ok[mode_series == "normal"]
        if not normal_rows.empty:
            df_ok = normal_rows.copy()
    if df_ok.empty:
        out_md.write_text("# Graph Values Reference\n\nNo successful rows found.\n")
        with out_csv.open("w", newline="") as f:
            writer = csv.writer(f)
            writer.writerow(["Metric", "VariedParameter", "X", "NetworkType", "Series", "Value"])
        return

    for col in [
        "VariedValue",
        "Throughput_Mbps",
        "Delay_ms",
        "PDR_pct",
        "DropRatio_pct",
        "EnergyConsumed_J",
    ]:
        df_ok[col] = pd.to_numeric(df_ok[col], errors="coerce")

    algo_labels = [
        ("hybrid", "Hybrid"),
        ("red", "RED"),
        ("codel", "CoDel"),
        ("pie", "PI"),
        ("droptail", "Drop-Tail"),
    ]
    varied_parameters = ["nNodes", "nFlows", "packetsPerSecond", "nodeSpeed"]

    with out_csv.open("w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(["Metric", "VariedParameter", "X", "NetworkType", "Series", "Value"])

        md_lines: list[str] = []
        md_lines.append("# Graph Values Reference")
        md_lines.append("")
        md_lines.append(f"Source CSV: {master_csv}")
        md_lines.append("")

        for metric in METRIC_SPECS.keys():
            for varied_parameter in varied_parameters:
                subset = df_ok[df_ok["VariedParameter"] == varied_parameter].copy()
                if metric == "EnergyConsumed_J":
                    subset = subset[subset["NetworkType"] == "wireless"]

                subset = subset.dropna(subset=["VariedValue", metric])
                if subset.empty:
                    continue

                md_lines.append(f"## {metric} vs {varied_parameter}")
                md_lines.append("")

                for network in sorted(subset["NetworkType"].unique()):
                    net = subset[subset["NetworkType"] == network]
                    x_values = sorted(net["VariedValue"].dropna().unique())
                    if not x_values:
                        continue

                    md_lines.append(f"### {network}")
                    md_lines.append("")
                    md_lines.append("| X | Mean | Hybrid | RED | CoDel | PI | Drop-Tail |")
                    md_lines.append("|---:|---:|---:|---:|---:|---:|---:|")

                    for x in x_values:
                        x_rows = net[net["VariedValue"] == x]
                        mean_val = float(x_rows[metric].mean())
                        writer.writerow([metric, varied_parameter, int(x), network, "ALL_ALG_MEAN", f"{mean_val:.6f}"])

                        algo_vals: dict[str, float] = {}
                        for algo_key, algo_label in algo_labels:
                            a_rows = x_rows[x_rows["Algorithm"] == algo_key]
                            val = float(a_rows[metric].mean()) if not a_rows.empty else float("nan")
                            algo_vals[algo_label] = val
                            if not a_rows.empty:
                                writer.writerow([metric, varied_parameter, int(x), network, algo_label, f"{val:.6f}"])

                        def fmt(v: float) -> str:
                            return "nan" if pd.isna(v) else f"{v:.4f}"

                        md_lines.append(
                            f"| {int(x)} | {mean_val:.4f} | {fmt(algo_vals['Hybrid'])} | {fmt(algo_vals['RED'])} | "
                            f"{fmt(algo_vals['CoDel'])} | {fmt(algo_vals['PI'])} | {fmt(algo_vals['Drop-Tail'])} |"
                        )
                    md_lines.append("")

        out_md.write_text("\n".join(md_lines))


def trend_text(df_ok: Any, network: str, varied_parameter: str, metric: str) -> str:
    sub = df_ok[
        (df_ok["NetworkType"] == network)
        & (df_ok["VariedParameter"] == varied_parameter)
    ].copy()
    if metric == "EnergyConsumed_J":
        sub = sub[sub["NetworkType"] == "wireless"]

    if sub.empty:
        return "Insufficient data."

    sub["VariedValue"] = pd.to_numeric(sub["VariedValue"], errors="coerce")
    sub[metric] = pd.to_numeric(sub[metric], errors="coerce")
    sub = sub.dropna(subset=["VariedValue", metric])
    if sub.empty:
        return "Insufficient data."

    agg = sub.groupby("VariedValue", as_index=False)[metric].mean().sort_values("VariedValue")
    if len(agg) < 2:
        return "Insufficient data."

    first = float(agg.iloc[0][metric])
    last = float(agg.iloc[-1][metric])

    if abs(first) < 1e-9:
        direction = "increased" if last > first else "decreased"
        return f"{direction} from {first:.3f} to {last:.3f}."

    change_pct = ((last - first) / abs(first)) * 100.0
    direction = "increased" if change_pct >= 0 else "decreased"
    return f"{direction} by {abs(change_pct):.2f}% ({first:.3f} -> {last:.3f})."


def write_report(master_csv: Path, plots: list[str], report_md: Path) -> None:
    ensure_dependencies()

    df = pd.read_csv(master_csv)
    df_ok = df[df["Status"] == "ok"].copy()
    if "BonusMode" in df_ok.columns:
        mode_series = df_ok["BonusMode"].fillna("normal")
        normal_rows = df_ok[mode_series == "normal"]
        if not normal_rows.empty:
            df_ok = normal_rows.copy()

    total_runs = len(df)
    successful_runs = len(df_ok)

    lines: list[str] = []
    lines.append("# Final Experiment Report")
    lines.append("")
    lines.append("## 1) Network Topologies Used")
    lines.append("- Wired topology: scalable Topology-3 style aggregation.")
    lines.append("  Sources connect to an aggregation router, then a core router, then one destination over a bottleneck link.")
    lines.append("- Wireless topology: WiFi 802.11g ad-hoc mobile network using AODV and random waypoint mobility.")
    lines.append("  Single bottleneck mode is enabled so hotspot sender/receiver stress queue behavior.")
    lines.append("")
    lines.append("## 2) Parameter Variation Summary")
    lines.append("| Parameter | Values | Applies To |")
    lines.append("|---|---|---|")
    lines.append("| Nodes | 20, 40, 60, 80, 100 | Wired + Wireless |")
    lines.append("| Flows | 10, 20, 30, 40, 50 | Wired + Wireless |")
    lines.append("| Traffic Rate (packets/s) | 100, 200, 300, 400, 500 | Wired + Wireless |")
    lines.append("| Node Speed (m/s) | 5, 10, 15, 20, 25 | Wireless only |")
    lines.append("")
    lines.append("## 3) Modifications Made in the Simulator")
    lines.append("- Added a unified wired simulation file with one coherent Topology-3 design and scalable node/flow/rate inputs.")
    lines.append("- Standardized wireless output format to the same CSV_RESULT schema used by wired runs.")
    lines.append("- Added wireless energy-consumption extraction from BasicEnergySource remaining energy.")
    lines.append("- Implemented a single Python orchestrator that collects all runs into one CSV and generates all plots.")
    lines.append("")
    lines.append("## 4) Results Execution Summary")
    lines.append(f"- Total runs attempted: {total_runs}")
    lines.append(f"- Successful runs: {successful_runs}")
    lines.append(f"- Failed runs: {total_runs - successful_runs}")
    lines.append("")
    lines.append("## 5) Discussion")
    lines.append("### Throughput and Delay vs Node Density")
    lines.append(
        "- Wired throughput with node increase: "
        + trend_text(df_ok, "wired", "nNodes", "Throughput_Mbps")
    )
    lines.append(
        "- Wireless throughput with node increase: "
        + trend_text(df_ok, "wireless", "nNodes", "Throughput_Mbps")
    )
    lines.append(
        "- Wired delay with node increase: "
        + trend_text(df_ok, "wired", "nNodes", "Delay_ms")
    )
    lines.append(
        "- Wireless delay with node increase: "
        + trend_text(df_ok, "wireless", "nNodes", "Delay_ms")
    )
    lines.append("")
    lines.append("### Impact of Mobility Speed (Wireless)")
    lines.append(
        "- Throughput vs speed: "
        + trend_text(df_ok, "wireless", "nodeSpeed", "Throughput_Mbps")
    )
    lines.append(
        "- Delay vs speed: "
        + trend_text(df_ok, "wireless", "nodeSpeed", "Delay_ms")
    )
    lines.append(
        "- Energy vs speed: "
        + trend_text(df_ok, "wireless", "nodeSpeed", "EnergyConsumed_J")
    )
    lines.append("")
    lines.append("## 6) Generated Plot Files")
    if plots:
        for p in plots:
            lines.append(f"- {p}")
    else:
        lines.append("- No plots were generated.")

    report_md.write_text("\n".join(lines))


def build_sweep_cases(args: argparse.Namespace) -> list[tuple[str, int, SweepConfig]]:
    base = SweepConfig(
        nNodes=args.base_nodes,
        nFlows=args.base_flows,
        packetsPerSecond=args.base_pps,
        nodeSpeed=args.base_speed,
    )

    cases: list[tuple[str, int, SweepConfig]] = []

    for v in args.nodes:
        cases.append(("nNodes", v, SweepConfig(v, base.nFlows, base.packetsPerSecond, base.nodeSpeed)))
    for v in args.flows:
        cases.append(("nFlows", v, SweepConfig(base.nNodes, v, base.packetsPerSecond, base.nodeSpeed)))
    for v in args.traffic_rates:
        cases.append(("packetsPerSecond", v, SweepConfig(base.nNodes, base.nFlows, v, base.nodeSpeed)))
    for v in args.speeds:
        cases.append(("nodeSpeed", v, SweepConfig(base.nNodes, base.nFlows, base.packetsPerSecond, v)))

    return cases


def build_bonus_static_cases(args: argparse.Namespace) -> list[tuple[str, int, SweepConfig]]:
    """Build Wi-Fi bonus cases with static nodes (nodeSpeed fixed to 0)."""
    base = SweepConfig(
        nNodes=args.base_nodes,
        nFlows=args.base_flows,
        packetsPerSecond=args.base_pps,
        nodeSpeed=0,
    )

    cases: list[tuple[str, int, SweepConfig]] = []

    for v in args.nodes:
        cases.append(("nNodes", v, SweepConfig(v, base.nFlows, base.packetsPerSecond, 0)))
    for v in args.flows:
        cases.append(("nFlows", v, SweepConfig(base.nNodes, v, base.packetsPerSecond, 0)))
    for v in args.traffic_rates:
        cases.append(("packetsPerSecond", v, SweepConfig(base.nNodes, base.nFlows, v, 0)))

    return cases


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Unified wired/wireless experiment runner")

    parser.add_argument("--ns3-path", default="./ns3", help="Path to ns-3 launcher")
    parser.add_argument(
        "--output-dir",
        default=None,
        help="Exact output directory to use (resume-safe, no auto timestamp)",
    )
    parser.add_argument(
        "--output-root",
        default="experiment_results",
        help="Parent directory for auto timestamped run folders",
    )
    parser.add_argument(
        "--run-name",
        default="run",
        help="Name prefix for auto timestamped run folders",
    )

    parser.add_argument("--clean", action="store_true", help="Delete output dir before run")
    parser.add_argument("--skip-build", action="store_true", help="Skip initial build")
    parser.add_argument("--plots-only", action="store_true", help="Only generate plots/report from existing CSV")
    parser.add_argument("--stop-on-error", action="store_true", help="Stop on first failed run")
    parser.add_argument("--skip-wired", action="store_true", help="Do not run wired experiments")
    parser.add_argument("--skip-wireless", action="store_true", help="Do not run wireless experiments")
    parser.add_argument("--run-bonus", action="store_true", help="Also run bonus static 802.11 suite (nodeSpeed=0)")
    parser.add_argument("--onlybonus", action="store_true", help="Run only bonus static 802.11 suite (nodeSpeed=0)")
    parser.add_argument("--skip-bonus", action="store_true", help="Skip bonus static suite even if --run-bonus is set")
    parser.add_argument(
        "--rerun-completed",
        action="store_true",
        help="Run simulations even if matching successful runs already exist in CSV",
    )

    parser.add_argument(
        "--wired-algorithms",
        type=parse_list_str,
        default=["hybrid", "red", "codel", "pie", "droptail"],
    )
    parser.add_argument(
        "--wireless-algorithms",
        type=parse_list_str,
        default=["hybrid", "red", "codel", "pie", "droptail"],
    )

    parser.add_argument("--nodes", type=parse_list_int, default=[20, 40, 60, 80, 100])
    parser.add_argument("--flows", type=parse_list_int, default=[10, 20, 30, 40, 50])
    parser.add_argument("--traffic-rates", type=parse_list_int, default=[30, 60, 90, 120, 150])
    parser.add_argument("--speeds", type=parse_list_int, default=[5, 10, 15, 20, 25])
    parser.add_argument("--rng-runs", type=parse_list_int, default=[1])

    parser.add_argument("--base-nodes", type=int, default=60)
    parser.add_argument("--base-flows", type=int, default=30)
    parser.add_argument("--base-pps", type=int, default=90)
    parser.add_argument("--base-speed", type=int, default=15)

    parser.add_argument("--packet-size", type=int, default=1024)
    parser.add_argument("--app-start-time", type=float, default=5.0)
    parser.add_argument("--app-stop-time", type=float, default=15.0)
    parser.add_argument("--sim-stop-time", type=float, default=20.0)

    parser.add_argument("--wired-queue-packets", type=int, default=100)
    parser.add_argument("--wired-bottleneck-mbps", type=int, default=10)
    parser.add_argument("--wired-incoming-ratio", type=int, default=20)
    parser.add_argument("--wired-aggregate-ratio", type=int, default=6)
    parser.add_argument("--wired-access-delay-ms", type=float, default=2.0)
    parser.add_argument("--wired-medium-delay-ms", type=float, default=5.0)
    parser.add_argument("--wired-bottleneck-delay-ms", type=float, default=10.0)

    parser.add_argument("--wireless-queue-packets", type=int, default=100)
    parser.add_argument("--wireless-single-bottleneck", dest="wireless_single_bottleneck", action="store_true", default=True)
    parser.add_argument(
        "--no-wireless-single-bottleneck",
        dest="wireless_single_bottleneck",
        action="store_false",
        help="Disable hotspot mode and distribute flows across wireless nodes",
    )
    parser.add_argument("--wireless-hotspot-node", type=int, default=0)
    parser.add_argument("--wireless-bottleneck-receiver", type=int, default=1)
    parser.add_argument("--wireless-pause-time", type=float, default=0.0)
    parser.add_argument("--wireless-area-size", type=float, default=150.0)
    parser.add_argument("--wireless-max-range-factor", type=float, default=1.5)
    parser.add_argument("--wireless-aodv-active-route-timeout-s", type=float, default=15.0)
    parser.add_argument("--wireless-aodv-rreq-retries", type=int, default=5)
    parser.add_argument("--wireless-initial-energy-j", type=float, default=1000000.0)

    parser.add_argument("--aqm-red-min-th-ratio", type=float, default=0.25)
    parser.add_argument("--aqm-red-max-th-ratio", type=float, default=0.75)
    parser.add_argument("--aqm-red-qw", type=float, default=0.004)
    parser.add_argument("--aqm-red-link-bandwidth-mbps", type=int, default=100)
    parser.add_argument("--aqm-red-link-delay-ms", type=float, default=5.0)

    parser.add_argument("--aqm-codel-target-ms", type=float, default=5.0)
    parser.add_argument("--aqm-codel-interval-ms", type=float, default=50.0)

    parser.add_argument("--aqm-pie-queue-delay-reference-ms", type=float, default=5.0)
    parser.add_argument("--aqm-pie-tupdate-ms", type=float, default=16.0)
    parser.add_argument("--aqm-pie-a", type=float, default=0.25)
    parser.add_argument("--aqm-pie-b", type=float, default=2.5)

    parser.add_argument("--aqm-hybrid-target-delay-ms", type=float, default=5.0)
    parser.add_argument("--aqm-hybrid-max-delay-ms", type=float, default=30.0)
    parser.add_argument("--aqm-hybrid-kp", type=float, default=0.4)
    parser.add_argument("--aqm-hybrid-ki", type=float, default=0.04)
    parser.add_argument("--aqm-hybrid-update-interval-ms", type=float, default=20.0)
    parser.add_argument("--aqm-hybrid-observation-window-ms", type=float, default=100.0)
    parser.add_argument("--aqm-hybrid-backstop-ratio", type=float, default=0.8)

    parser.add_argument("--run-timeout-sec", type=int, default=1800)

    parser.add_argument(
        "--report-values-md-name",
        default="graph_values_reference.md",
        help="Markdown filename for per-plot raw values inside the output run directory",
    )
    parser.add_argument(
        "--report-values-csv-name",
        default="graph_values_reference.csv",
        help="CSV filename for per-plot raw values inside the output run directory",
    )
    parser.add_argument(
        "--no-update-latest-values",
        action="store_true",
        help="Do not mirror latest graph values to workspace root files",
    )

    return parser.parse_args()


def validate_args(args: argparse.Namespace) -> None:
    if args.packet_size <= 0:
        raise ValueError("--packet-size must be > 0")

    if not args.wired_algorithms:
        raise ValueError("--wired-algorithms cannot be empty")
    if not args.wireless_algorithms:
        raise ValueError("--wireless-algorithms cannot be empty")
    if args.skip_wired and args.skip_wireless:
        raise ValueError("Cannot set both --skip-wired and --skip-wireless")
    if args.onlybonus and args.skip_bonus:
        raise ValueError("Cannot set both --onlybonus and --skip-bonus")
    if args.onlybonus and args.skip_wireless:
        raise ValueError("--onlybonus requires wireless runs, so do not set --skip-wireless")
    if not args.rng_runs:
        raise ValueError("--rng-runs cannot be empty")
    if any(r <= 0 for r in args.rng_runs):
        raise ValueError("--rng-runs must contain positive integers")

    valid_wired = {"hybrid", "red", "codel", "pie", "droptail"}
    bad_wired = [a for a in args.wired_algorithms if a not in valid_wired]
    if bad_wired:
        raise ValueError(f"Invalid wired algorithms: {bad_wired}")

    valid_wireless = {"hybrid", "red", "codel", "pie", "droptail"}
    bad_wireless = [a for a in args.wireless_algorithms if a not in valid_wireless]
    if bad_wireless:
        raise ValueError(
            f"Invalid wireless algorithms: {bad_wireless}. Use: hybrid, red, codel, pie, droptail."
        )

    if (
        args.aqm_red_min_th_ratio <= 0.0
        or args.aqm_red_max_th_ratio <= 0.0
        or args.aqm_red_max_th_ratio <= args.aqm_red_min_th_ratio
        or args.aqm_red_qw <= 0.0
        or args.aqm_red_link_bandwidth_mbps <= 0
        or args.aqm_red_link_delay_ms <= 0.0
        or args.aqm_codel_target_ms <= 0.0
        or args.aqm_codel_interval_ms <= 0.0
        or args.aqm_pie_queue_delay_reference_ms <= 0.0
        or args.aqm_pie_tupdate_ms <= 0.0
        or args.aqm_pie_a <= 0.0
        or args.aqm_pie_b <= 0.0
        or args.aqm_hybrid_target_delay_ms <= 0.0
        or args.aqm_hybrid_max_delay_ms <= 0.0
        or args.aqm_hybrid_kp <= 0.0
        or args.aqm_hybrid_ki <= 0.0
        or args.aqm_hybrid_update_interval_ms <= 0.0
        or args.aqm_hybrid_observation_window_ms <= 0.0
        or args.aqm_hybrid_backstop_ratio <= 0.0
        or args.aqm_hybrid_backstop_ratio >= 1.0
        or args.wireless_aodv_active_route_timeout_s <= 0.0
        or args.wireless_aodv_rreq_retries <= 0
        or args.wireless_initial_energy_j <= 0.0
    ):
        raise ValueError("Invalid shared AQM tuning parameters")


def main() -> int:
    args = parse_args()

    try:
        validate_args(args)
    except ValueError as exc:
        print(f"Argument error: {exc}", file=sys.stderr)
        return 2

    ns3_path = Path(args.ns3_path).resolve()
    if not ns3_path.exists():
        print(f"ns-3 launcher not found: {ns3_path}", file=sys.stderr)
        return 2

    if args.plots_only and not args.output_dir:
        print(
            "For --plots-only, pass --output-dir to an existing run folder.",
            file=sys.stderr,
        )
        return 2

    if args.output_dir:
        out_dir = Path(args.output_dir).resolve()
        output_mode = "explicit"
    else:
        out_dir = make_timestamped_output_dir(args.output_root, args.run_name)
        output_mode = "timestamped"

    raw_dir = out_dir / "raw"
    plots_dir = out_dir / "plots"
    master_csv = out_dir / "all_results.csv"
    report_md = out_dir / "final_report.md"

    if output_mode == "timestamped":
        print(f"Auto output directory: {out_dir}")
    else:
        print(f"Using output directory: {out_dir}")

    if args.clean and out_dir.exists():
        shutil.rmtree(out_dir)

    out_dir.mkdir(parents=True, exist_ok=True)
    raw_dir.mkdir(parents=True, exist_ok=True)

    if args.plots_only:
        if not master_csv.exists():
            print(f"Missing CSV for plots-only mode: {master_csv}", file=sys.stderr)
            return 2
        plots = generate_plots(master_csv, plots_dir)
        write_report(master_csv, plots, report_md)
        values_md = out_dir / args.report_values_md_name
        values_csv = out_dir / args.report_values_csv_name
        export_graph_values(master_csv, values_md, values_csv)

        if not args.no_update_latest_values:
            latest_md = ns3_path.parent / "graph_values_latest.md"
            latest_csv = ns3_path.parent / "graph_values_latest.csv"
            shutil.copyfile(values_md, latest_md)
            shutil.copyfile(values_csv, latest_csv)

        print(f"Plots generated in: {plots_dir}")
        print(f"Report generated: {report_md}")
        print(f"Graph values markdown: {values_md}")
        print(f"Graph values csv: {values_csv}")
        if not args.no_update_latest_values:
            print(f"Latest graph values markdown: {latest_md}")
            print(f"Latest graph values csv: {latest_csv}")
        return 0

    if not args.skip_build:
        print("Building project once before sweep...")
        build_proc = run_command([str(ns3_path)], cwd=ns3_path.parent, timeout=args.run_timeout_sec)
        if build_proc.returncode != 0:
            print("Build failed.", file=sys.stderr)
            if build_proc.stderr.strip():
                print(build_proc.stderr.strip().splitlines()[-1], file=sys.stderr)
            return build_proc.returncode

    cases = build_sweep_cases(args)
    bonus_cases = build_bonus_static_cases(args)

    run_normal_suite = not args.onlybonus
    run_bonus_suite = args.onlybonus or (args.run_bonus and not args.skip_bonus)

    rows: list[dict[str, Any]] = load_existing_rows(master_csv)
    completed_keys = existing_success_keys(rows)
    next_run_id = get_next_run_id(rows)
    if rows:
        print(
            f"Resume mode: loaded {len(rows)} previous row(s) from {master_csv} "
            f"with {len(completed_keys)} completed run key(s)."
        )

    # Wired runs use node/flow/rate sweeps. nodeSpeed sweep is wireless-only.
    wired_cases = [c for c in cases if c[0] != "nodeSpeed"]
    wireless_cases = list(cases)

    wired_planned = 0
    wireless_planned = 0
    bonus_planned = 0

    if run_normal_suite:
        wired_planned = 0 if args.skip_wired else len(wired_cases) * len(args.wired_algorithms)
        wireless_planned = 0 if args.skip_wireless else len(wireless_cases) * len(args.wireless_algorithms)

    if run_bonus_suite:
        bonus_planned = 0 if args.skip_wireless else len(bonus_cases) * len(args.wireless_algorithms)

    total_runs = (wired_planned + wireless_planned + bonus_planned) * len(args.rng_runs)
    print(f"Total runs planned: {total_runs}")

    failures = 0
    skipped = 0

    def handle_one_case(
        network: str,
        varied_parameter: str,
        varied_value: int,
        cfg: SweepConfig,
        algorithm: str,
        rng_run: int,
        bonus_mode: str,
    ) -> int:
        nonlocal failures, skipped, next_run_id, rows, completed_keys

        args._current_rng_run = rng_run
        ns3_arg = build_ns3_argument(network, algorithm, cfg, args)
        run_key = build_run_key(network, algorithm, varied_parameter, varied_value, ns3_arg, bonus_mode)

        if (not args.rerun_completed) and run_key in completed_keys:
            skipped += 1
            print(
                f"[skip] {network}/{algorithm} {varied_parameter}={varied_value} RngRun={rng_run} "
                f"mode={bonus_mode} (already completed in existing CSV)"
            )
            return 0

        run_id = next_run_id
        next_run_id += 1
        row = run_one(
            run_id=run_id,
            run_key=run_key,
            network=network,
            algorithm=algorithm,
            varied_parameter=varied_parameter,
            varied_value=varied_value,
            bonus_mode=bonus_mode,
            rng_run=rng_run,
            cfg=cfg,
            args=args,
            ns3_path=ns3_path,
            raw_dir=raw_dir,
            ns3_arg=ns3_arg,
        )
        rows.append(row)
        write_results_csv(rows, master_csv)

        if row["Status"] != "ok":
            failures += 1
            if args.stop_on_error:
                return 1
        else:
            completed_keys.add(run_key)

        return 0

    for rng_run in args.rng_runs:
        if run_normal_suite:
            if not args.skip_wired:
                for varied_parameter, varied_value, cfg in wired_cases:
                    for algorithm in args.wired_algorithms:
                        status = handle_one_case(
                            "wired",
                            varied_parameter,
                            varied_value,
                            cfg,
                            algorithm,
                            rng_run,
                            "normal",
                        )
                        if status != 0:
                            return status

            if not args.skip_wireless:
                for varied_parameter, varied_value, cfg in wireless_cases:
                    for algorithm in args.wireless_algorithms:
                        status = handle_one_case(
                            "wireless",
                            varied_parameter,
                            varied_value,
                            cfg,
                            algorithm,
                            rng_run,
                            "normal",
                        )
                        if status != 0:
                            return status

        if run_bonus_suite and not args.skip_wireless:
            for varied_parameter, varied_value, cfg in bonus_cases:
                for algorithm in args.wireless_algorithms:
                    status = handle_one_case(
                        "wireless",
                        varied_parameter,
                        varied_value,
                        cfg,
                        algorithm,
                        rng_run,
                        "bonus_static",
                    )
                    if status != 0:
                        return status

    write_results_csv(rows, master_csv)
    print(f"Unified CSV written: {master_csv}")
    print(f"Skipped already-completed runs: {skipped}")

    plots = generate_plots(master_csv, plots_dir)
    write_report(master_csv, plots, report_md)

    values_md = out_dir / args.report_values_md_name
    values_csv = out_dir / args.report_values_csv_name
    export_graph_values(master_csv, values_md, values_csv)

    if not args.no_update_latest_values:
        latest_md = ns3_path.parent / "graph_values_latest.md"
        latest_csv = ns3_path.parent / "graph_values_latest.csv"
        shutil.copyfile(values_md, latest_md)
        shutil.copyfile(values_csv, latest_csv)

    print(f"Plots directory: {plots_dir}")
    print(f"Final report: {report_md}")
    print(f"Graph values markdown: {values_md}")
    print(f"Graph values csv: {values_csv}")
    if not args.no_update_latest_values:
        print(f"Latest graph values markdown: {latest_md}")
        print(f"Latest graph values csv: {latest_csv}")

    if failures > 0:
        print(f"Completed with failures: {failures}", file=sys.stderr)
        return 1

    print("All runs completed successfully.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
