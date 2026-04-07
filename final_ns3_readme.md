# Final NS-3 Project README

This is the complete beginner-friendly guide for the final unified AQM workflow.
# The Network Simulator, Version 3

## Overwhelmed? Fresh Report In 3 Steps

Use this if you just want a new full report from scratch.

1. Activate the project environment:

```shell
source .venv/bin/activate
```

2. Run the full unified sweep (all configured cases):

```shell
python3 scratch/run_unified_final_sweep.py --run-name final
```

3. Open the newest output folder under `experiment_results/` and use:
- `final_report.md` (auto-generated run report)
- `graph_values_reference.md` and `graph_values_reference.csv` (exact graph values for that run)
- `graph_values_latest.md` and `graph_values_latest.csv` (auto-updated latest mirror files)

If you only want to refresh plots/report from an existing run folder (no re-simulation):

```shell
python3 scratch/run_unified_final_sweep.py --plots-only --output-dir "report stuff/run_20260407_113247" --skip-build
```

Tip: replace the output-dir path with your target run folder.

## Emergency Mode: Tiny Wi-Fi Runs Only (1 to 3 runs)

If you are debugging instability, do not run full sweeps.

Run one direct Wi-Fi case:

```bash
python3 ./ns3 run --quiet "scratch/wifi_mobile_unified --algorithm=hybrid --nNodes=40 --nFlows=20 --packetsPerSecond=80 --nodeSpeed=20 --RngRun=1 --areaSize=60 --maxRangeFactor=2.0"
```

Run the same case with 3 seeds only:

```bash
for rep in 1 2 3; do
  python3 ./ns3 run --quiet "scratch/wifi_mobile_unified --algorithm=hybrid --nNodes=40 --nFlows=20 --packetsPerSecond=80 --nodeSpeed=20 --RngRun=${rep} --areaSize=60 --maxRangeFactor=2.0"
done
```

Runner-based tiny Wi-Fi batch (still small):

```bash
python3 scratch/run_unified_final_sweep.py \
  --skip-build \
  --clean \
  --skip-wired \
  --wireless-algorithms hybrid \
  --nodes 40 \
  --flows 20 \
  --traffic-rates 40,60,80 \
  --speeds 20 \
  --rng-runs 1,2,3 \
  --wireless-area-size 60 \
  --wireless-max-range-factor 2.0 \
  --run-name wifi_micro_debug
```

Rule of thumb:
- Start with exactly 1 case.
- Then do 3 seeds.
- Only then widen one axis.

## Finals Readiness: Fixed Issues Summary

- AODV control starvation mitigation:
  - `scratch/wifi_mobile_unified.cc` now uses tunable and safer defaults:
    - `aodvActiveRouteTimeoutS=15.0`
    - `aodvRreqRetries=5`
- Energy depletion false-positive avoidance:
  - `scratch/wifi_mobile_unified.cc` default `initialEnergyJ=1000000.0`
- Repeatability support:
  - `scratch/run_unified_final_sweep.py` supports `--rng-runs` and passes `--RngRun` to ns-3.
- Safer offered-load defaults for Wi-Fi:
  - Runner `--traffic-rates` defaults now: `30,60,90,120,150`
  - Runner `--base-pps` default now: `90`
- Queue size parity (wired vs wireless):
  - Runner defaults now both `100` packets (`--wired-queue-packets`, `--wireless-queue-packets`).
- Bonus static mode support added:
  - `--run-bonus` to add static Wi-Fi suite (nodeSpeed=0)
  - `--onlybonus` to run only static suite
  - `--skip-bonus` to disable bonus suite


## 1) What Has Been Done

### Core pipeline unification
- Added one unified wired simulator:
  - `scratch/wired_topology3_unified.cc`
- Added one unified wireless simulator with algorithm switch:
  - `scratch/wifi_mobile_unified.cc`
- Added one unified Python runner:
  - `scratch/run_unified_final_sweep.py`

### Standardized output
- Both wired and wireless emit one parseable line format:
  - `CSV_RESULT,network,algorithm,nNodes,nFlows,pps,speed,throughput,delay,pdr,drop,energy`
- Runner writes one combined CSV with persistent run metadata:
  - `<output_dir>/all_results.csv`
- Runner auto-generates:
  - `<output_dir>/plots/`
  - `<output_dir>/final_report.md`

### Persistent resume system (new)
- If `all_results.csv` already exists and you do **not** use `--clean`, the runner now:
  - loads old rows,
  - detects already completed runs,
  - skips them automatically,
  - appends only new runs.
- Every row now stores run timestamps and duration:
  - `RunStartedAtUtc`, `RunFinishedAtUtc`, `RunDurationSec`
- If you want to force rerunning already completed cases:
  - use `--rerun-completed`
- Default output behavior now avoids overwrite:
  - if `--output-dir` is not provided, runner creates a new timestamped folder in `--output-root`
  - folder format: `<run-name>_YYYYMMDD_HHMMSS`

### Safe cleanup and backup
- Old split WiFi files were moved (not deleted) to:
  - `old_simulations/backup_20260406_213000_wifi_split_cleanup/`
- Older wireless/WPAN cleanup backup exists under:
  - `old_simulations/backup_20260406_164232_wireless_cleanup/`

### Direct answer (important)
- You do not need separate 5 WiFi simulation files for active workflow anymore.
- `scratch/wifi_mobile_unified.cc` already supports:
  - `hybrid`, `red`, `codel`, `pie`, `droptail`

## 2) Where Things Are

### Active files (use these)
- Main runner: `scratch/run_unified_final_sweep.py`
- Main wired simulator: `scratch/wired_topology3_unified.cc`
- Main wireless simulator: `scratch/wifi_mobile_unified.cc`
- Extra notes: `scratch/UNIFIED_PIPELINE_README.md`

### Auto-generated outputs
- Output folder default pattern: `experiment_results/run_YYYYMMDD_HHMMSS/`
- Combined CSV: `<output_dir>/all_results.csv`
- Raw logs: `<output_dir>/raw/`
- Plots: `<output_dir>/plots/`
- Final report: `<output_dir>/final_report.md`

### Archived files
- Split WiFi backup: `old_simulations/backup_20260406_213000_wifi_split_cleanup/`
- Legacy wireless/WPAN backup: `old_simulations/backup_20260406_164232_wireless_cleanup/`
- Legacy wired files: `scratch/legacy_wired/`

## 3) Topology Diagrams (Actual Topologies Used)

These are the topologies currently used by the code, not placeholder diagrams.

### 3.1 Wired topology used by `wired_topology3_unified.cc`

```text
Many source hosts                    Bottleneck path

S0 ----\
S1 -----\
S2 ------\
...       +--> [Aggregation Router] --> [Core Router: AQM queue on egress] --> [Destination Host]
S(n-2) --/

Where:
- Sources are node IDs 0 .. nNodes-2
- Destination host is node ID nNodes-1
- Aggregation router is node ID nNodes
- Core router is node ID nNodes+1
```

Code anchors:
- Topology declaration comment: `scratch/wired_topology3_unified.cc` ("Topology 3 (scaled)")
- Node creation: `nodes.Create(nNodes + 2)`
- Link setup: `p2pAccess`, `p2pAggregate`, `p2pBottleneck`
- Bottleneck AQM install: `ConfigureQueueDisc(...)` then `tch.Install(NetDeviceContainer(bottleneckLink.Get(0)))`

### 3.2 Wireless topology used by `wifi_mobile_unified.cc`

```text
Ad-hoc WiFi mesh (AODV routing) with mobility

 [Node0]  [Node1]  [Node2] ... [NodeN-1]
    \        |       /          /
      ------ 802.11g Ad-hoc ----

Traffic modes:
1) singleBottleneck = true (default)
   - All flows forced from hotspotNode -> bottleneckReceiver
   - Queue disc installed only on hotspot node device

2) singleBottleneck = false
   - Flows distributed as src=i%nNodes, dst=(i+1)%nNodes
   - Queue disc installed on all devices
```

Code anchors:
- WiFi mode: `wifi.SetStandard(WIFI_STANDARD_80211g)`
- Mobility: `RandomWaypointMobilityModel` or `ConstantPositionMobilityModel`
- Bottleneck mode switch: `if (singleBottleneck) { queueDevices.Add(devices.Get(hotspotNode)); }`
- Traffic loop: `for (uint32_t i = 0; i < nFlows; ++i)`

## 4) How To Run (Noob Version)

### 4.1 Prerequisites

From project root:

```bash
./ns3
```

If Python plotting libraries are missing:

```bash
pip install pandas matplotlib
```

### 4.2 Fast run (quick sanity)

```bash
python3 scratch/run_unified_final_sweep.py \
  --skip-build \
  --clean \
  --output-dir experiment_result_final \
  --wired-algorithms red \
  --wireless-algorithms red,codel \
  --nodes 20 \
  --flows 10 \
  --traffic-rates 100 \
  --speeds 5 \
  --base-nodes 20 \
  --base-flows 10 \
  --base-pps 100 \
  --base-speed 5
```

### 4.3 Full run (default full sweep)

```bash
python3 scratch/run_unified_final_sweep.py --clean
```

### 4.4 Re-generate only plots/report

```bash
python3 scratch/run_unified_final_sweep.py --plots-only
```

Important:
- `--plots-only` requires `--output-dir` to point to an existing run folder.

## 5) Full Python Runner Option Reference (Every Switch)

Source of truth: `scratch/run_unified_final_sweep.py` in `parse_args()`.

### 5.1 Path and control options

| Option | Type | Default | Meaning |
|---|---|---|---|
| `--ns3-path` | string | `./ns3` | Path to ns-3 launcher script |
| `--output-dir` | string | none | Exact output directory (good for resume mode) |
| `--output-root` | string | `experiment_results` | Parent folder for auto timestamped runs |
| `--run-name` | string | `run` | Prefix for auto timestamped run folder names |
| `--clean` | flag | false | Delete output directory before run |
| `--skip-build` | flag | false | Skip build step |
| `--plots-only` | flag | false | Do not run simulations, only regenerate plots/report from CSV |
| `--stop-on-error` | flag | false | Stop immediately when one run fails |
| `--skip-wired` | flag | false | Run wireless only |
| `--skip-wireless` | flag | false | Run wired only |
| `--run-bonus` | flag | false | Also run static Wi-Fi bonus suite (nodeSpeed=0) |
| `--onlybonus` | flag | false | Run only static Wi-Fi bonus suite |
| `--skip-bonus` | flag | false | Skip bonus suite even if `--run-bonus` is set |
| `--rerun-completed` | flag | false | Ignore resume cache and rerun cases even if already completed |
| `--run-timeout-sec` | int | 1800 | Timeout per simulation command |

### 5.2 Algorithm options

| Option | Type | Default | Meaning |
|---|---|---|---|
| `--wired-algorithms` | csv string list | `hybrid,red,codel,pie,droptail` | Wired algorithms to test |
| `--wireless-algorithms` | csv string list | `hybrid,red,codel,pie,droptail` | Wireless algorithms to test |

Allowed names:
- `hybrid`, `red`, `codel`, `pie`, `droptail`

### 5.3 Sweep axis options

| Option | Type | Default | Meaning |
|---|---|---|---|
| `--nodes` | csv int list | `20,40,60,80,100` | Values for nNodes sweep |
| `--flows` | csv int list | `10,20,30,40,50` | Values for nFlows sweep |
| `--traffic-rates` | csv int list | `30,60,90,120,150` | Values for packetsPerSecond sweep |
| `--speeds` | csv int list | `5,10,15,20,25` | Values for nodeSpeed sweep |
| `--rng-runs` | csv int list | `1` | Seed list passed as RngRun for repeatability |

### 5.4 Base values (used while sweeping one axis at a time)

| Option | Type | Default | Meaning |
|---|---|---|---|
| `--base-nodes` | int | 60 | nNodes used when sweeping other parameters |
| `--base-flows` | int | 30 | nFlows used when sweeping other parameters |
| `--base-pps` | int | 90 | packetsPerSecond used when sweeping other parameters |
| `--base-speed` | int | 15 | nodeSpeed used when sweeping other parameters |

### 5.5 Common traffic timing options

| Option | Type | Default | Meaning |
|---|---|---|---|
| `--packet-size` | int | 1024 | Packet size in bytes |
| `--app-start-time` | float | 5.0 | Application start time (s) |
| `--app-stop-time` | float | 15.0 | Application stop time (s) |
| `--sim-stop-time` | float | 20.0 | Simulation stop time (s) |

### 5.6 Wired-specific options

| Option | Type | Default | Meaning |
|---|---|---|---|
| `--wired-queue-packets` | int | 100 | Wired queue size (packets) |
| `--wired-bottleneck-mbps` | int | 10 | Bottleneck link bandwidth |
| `--wired-incoming-ratio` | int | 20 | Access-link bandwidth ratio over bottleneck |
| `--wired-aggregate-ratio` | int | 6 | Aggregation-link bandwidth ratio over bottleneck |
| `--wired-access-delay-ms` | float | 2.0 | Access-link delay |
| `--wired-medium-delay-ms` | float | 5.0 | Aggregation-link delay |
| `--wired-bottleneck-delay-ms` | float | 10.0 | Bottleneck delay |

### 5.7 Wireless-specific options

| Option | Type | Default | Meaning |
|---|---|---|---|
| `--wireless-queue-packets` | int | 100 | Wireless queue size (packets) |
| `--wireless-single-bottleneck` | flag | true | Force all flows from hotspot to receiver |
| `--no-wireless-single-bottleneck` | flag | false | Disable hotspot mode and distribute flows |
| `--wireless-hotspot-node` | int | 0 | Source node ID when bottleneck mode is on |
| `--wireless-bottleneck-receiver` | int | 1 | Destination node ID when bottleneck mode is on |
| `--wireless-pause-time` | float | 0.0 | RandomWaypoint pause time |
| `--wireless-area-size` | float | 150.0 | Mobility area size |
| `--wireless-max-range-factor` | float | 1.5 | Radio range multiplier |
| `--wireless-aodv-active-route-timeout-s` | float | 15.0 | AODV active route timeout in seconds |
| `--wireless-aodv-rreq-retries` | int | 5 | AODV route request retry limit |
| `--wireless-initial-energy-j` | float | 1000000.0 | Initial energy per node |

Important note for noobs:
- Default is hotspot mode (single bottleneck) because it stresses queue control clearly.
- If you want distributed flow mode, add `--no-wireless-single-bottleneck`.

## 6) How To Run With Different Values (Examples)

### Example A: Change output folder

```bash
python3 scratch/run_unified_final_sweep.py --clean --output-dir my_results
```

### Example A2: Auto-create timestamped folders with custom name

```bash
python3 scratch/run_unified_final_sweep.py --run-name thesis --output-root experiment_results
```

Example generated folder:
- `experiment_results/thesis_20260407_013355/`

### Example B: Run only selected algorithms

```bash
python3 scratch/run_unified_final_sweep.py \
  --clean \
  --wired-algorithms red,codel \
  --wireless-algorithms red,pie
```

### Example C: Custom sweep ranges

```bash
python3 scratch/run_unified_final_sweep.py \
  --clean \
  --nodes 20,50,80 \
  --flows 10,30 \
  --traffic-rates 100,250,500 \
  --speeds 5,15,25
```

### Example D: Keep one axis fixed using base values

```bash
python3 scratch/run_unified_final_sweep.py \
  --clean \
  --base-nodes 40 \
  --base-flows 20 \
  --base-pps 200 \
  --base-speed 10
```

### Example E: Override wired link model

```bash
python3 scratch/run_unified_final_sweep.py \
  --clean \
  --wired-bottleneck-mbps 20 \
  --wired-incoming-ratio 10 \
  --wired-aggregate-ratio 4 \
  --wired-access-delay-ms 1.0 \
  --wired-medium-delay-ms 3.0 \
  --wired-bottleneck-delay-ms 8.0
```

### Example F: Override wireless mobility model knobs

```bash
python3 scratch/run_unified_final_sweep.py \
  --clean \
  --wireless-hotspot-node 2 \
  --wireless-bottleneck-receiver 7 \
  --wireless-pause-time 1.0 \
  --wireless-area-size 250 \
  --wireless-max-range-factor 2.0
```

### Example G: Skip build for repeated experiments

```bash
python3 scratch/run_unified_final_sweep.py --skip-build --clean
```

### Example H: Plot/report only from existing CSV

```bash
python3 scratch/run_unified_final_sweep.py --plots-only --output-dir experiment_results/thesis_20260407_013355
```

### Example I: Resume after app close / PC restart

```bash
python3 scratch/run_unified_final_sweep.py --output-dir experiment_results/thesis_20260407_013355
```

This will continue from existing `all_results.csv` and skip completed runs.

### Example J: Force rerun everything without deleting old folder

```bash
python3 scratch/run_unified_final_sweep.py --output-dir experiment_results/thesis_20260407_013355 --rerun-completed
```

### Example K: Wi-Fi micro debug (small batch only)

```bash
python3 scratch/run_unified_final_sweep.py \
  --skip-build \
  --skip-wired \
  --wireless-algorithms hybrid \
  --nodes 40 \
  --flows 20 \
  --traffic-rates 60,80 \
  --speeds 20 \
  --rng-runs 1,2,3 \
  --wireless-area-size 60 \
  --wireless-max-range-factor 2.0 \
  --run-name wifi_micro
```

### Example L: Run normal + bonus static Wi-Fi suite

```bash
python3 scratch/run_unified_final_sweep.py --run-bonus --run-name finals_with_bonus
```

### Example M: Run only bonus static suite

```bash
python3 scratch/run_unified_final_sweep.py --onlybonus --skip-wired --run-name finals_bonus_only
```

## 7) How the Runner Actually Generates Cases

Source: `build_sweep_cases(args)` in `scratch/run_unified_final_sweep.py`.

Runner creates cases in four groups:
- nNodes sweep
- nFlows sweep
- packetsPerSecond sweep
- nodeSpeed sweep

For wired:
- It excludes `nodeSpeed` cases.

For wireless:
- It includes all four groups.

This design is why tiny one-value sweeps can create rows that look repetitive.

## 8) How To Read the Code (Beginner Path)

Read in this order:
1. `scratch/run_unified_final_sweep.py`
2. `scratch/wired_topology3_unified.cc`
3. `scratch/wifi_mobile_unified.cc`

Why this order:
- Python runner decides what commands are executed.
- C++ files define one simulation run behavior and metric output.

## 9) Section-by-Section Guide: `wired_topology3_unified.cc`

Think of this file as one scalable wired congestion lab.

### Section A: Includes + helpers
- Includes ns-3 modules for p2p, apps, flow monitor, queue discs.
- Helper functions:
  - `NormalizeAlgorithm(...)`
  - `IsSupportedAlgorithm(...)`
  - `ConfigureQueueDisc(...)`
  - `NextSubnet(...)`

### Section B: CLI options (`CommandLine cmd`)
- Declares algorithm, topology scale, traffic, queue, link, and timing controls.

### Section C: Validation
- Rejects invalid node/flow/timing/ratio settings early.

### Section D: Topology creation
- Creates `nNodes + 2` nodes for sources+destination+2 routers.

### Section E: Link classes
- `p2pAccess` (fast), `p2pAggregate` (medium), `p2pBottleneck` (slow).

### Section F: AQM installation
- Applies selected queue disc only on bottleneck egress device.

### Section G: IP + routing
- Assigns subnets and populates global routing.

### Section H: Traffic generation
- UDP flows from rotating source IDs to destination host.

### Section I: Metrics
- Uses `FlowMonitor` for throughput, delay, pdr, drop.

### Section J: CSV output
- Prints `CSV_RESULT,wired,...` one-line row for parser.

## 10) Section-by-Section Guide: `wifi_mobile_unified.cc`

Think of this as one mobile ad-hoc WiFi testbed with selectable AQM.

### Section A: Includes + algorithm helpers
- Normalizes algorithm name and maps it to queue-disc type.

### Section B: CLI options (`CommandLine cmd`)
- Controls node count, flows, pps, packet size, queue, mobility, timing, and bottleneck mode.

### Section C: Validation
- Rejects invalid geometry, timing, queue, and port-range settings.

### Section D: WiFi PHY/MAC setup
- Uses 802.11g ad-hoc with constant rate manager and range propagation model.

### Section E: Mobility model
- Uses constant position (speed <= 0) or random waypoint (speed > 0).

### Section F: Routing
- Installs AODV and IP stack.

### Section G: Queue installation
- In bottleneck mode, queue disc is installed only on hotspot node device.
- Otherwise queue disc is installed on all devices.

### Section H: Energy model
- Installs `BasicEnergySource` and WiFi radio energy model.
- Computes consumed energy from initial minus remaining energy.

### Section I: Traffic + monitoring
- Builds UDP OnOff flows and sink apps.
- Collects packet/byte/delay stats via `FlowMonitor`.

### Section J: CSV output
- Prints `CSV_RESULT,wireless,<algorithm>,...` for Python parser.

## 11) Troubleshooting

### Build fails

```bash
./ns3
```

Then rerun with `--skip-build` only after build succeeds.

### CSV_RESULT not found
- Check logs in:
  - `<output_dir>/raw/*.stdout.log`
  - `<output_dir>/raw/*.stderr.log`

Common causes:
- wrong executable path
- invalid arguments
- runtime return code non-zero

### Plot generation fails

```bash
pip install pandas matplotlib
```

## 12) Final Practical Notes

- Active production workflow is unified.
- Split WiFi files are archived, not deleted.
- For final submissions use:

```bash
python3 scratch/run_unified_final_sweep.py --run-name final_submission
```

- For fast debug cycles, start with tiny sweep values first.
