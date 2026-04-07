# Unified Pipeline Guide

## Main runner
- Script: `scratch/run_unified_final_sweep.py`
- Default output directory pattern: `experiment_results/run_YYYYMMDD_HHMMSS`
- Use `--run-name` to customize prefix, or `--output-dir` for explicit path

## Exactly where outputs go
- Unified CSV: `<output_dir>/all_results.csv`
- Raw stdout/stderr logs per run: `<output_dir>/raw/`
- Generated PNG plots: `<output_dir>/plots/`
- Auto report markdown: `<output_dir>/final_report.md`

## Simulation sources used by this runner
- Wired single coherent topology: `scratch/wired_topology3_unified.cc`
- Wireless single coherent topology: `scratch/wifi_mobile_unified.cc`
- Wireless algorithms supported in one file: `hybrid`, `red`, `codel`, `pie`, `droptail`

## Topology quick view

### Wired (actual topology)
```text
S0..S(n-2) -> [Aggregation Router] -> [Core Router + AQM Queue] -> [Destination]
```

### Wireless (actual topology)
```text
Ad-hoc WiFi mesh (AODV + mobility)
Default mode: singleBottleneck=true, all flows hotspotNode -> bottleneckReceiver
```

For section-by-section code walkthrough and full topology explanation, see:
- `final_ns3_readme.md`

## Individual WiFi simulation files
- No longer used by the active runner.
- Archived safely in backup folder:
  `old_simulations/backup_20260406_213000_wifi_split_cleanup/`

## Required sweeps (defaults in runner)
- Nodes: 20, 40, 60, 80, 100
- Flows: 10, 20, 30, 40, 50
- Traffic rate (pps): 100, 200, 300, 400, 500
- Speed (wireless only): 5, 10, 15, 20, 25

## Run commands
```bash
# Full run (build + sweep + csv + plots + report)
python3 scratch/run_unified_final_sweep.py --run-name final

# Skip build if project already built
python3 scratch/run_unified_final_sweep.py --skip-build --run-name quicktest

# Regenerate only plots/report from existing CSV
python3 scratch/run_unified_final_sweep.py --plots-only --output-dir <existing_output_dir>
```

## Resume behavior (important)
- If output CSV already exists and you do not pass `--clean`, runner resumes.
- Completed runs are auto-skipped.
- Use `--rerun-completed` to force rerunning existing completed cases.

## Full runner option reference
- Every Python runner switch with default value is documented in:
  `final_ns3_readme.md` ("Full Python Runner Option Reference")

## Legacy file safety
- Legacy wireless files moved to backup under:
  `old_simulations/backup_YYYYMMDD_HHMMSS_wireless_cleanup/`
- Split WiFi scratch files also moved to:
  `old_simulations/backup_20260406_213000_wifi_split_cleanup/`
- Wired legacy topology-3 files copied back into:
  `scratch/legacy_wired/`
