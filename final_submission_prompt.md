
1.  **Wireless 802.11 (Mobile)**
2.  **Wireless 802.15.4 (Static)**


---

### Prompt 1: For the 802.11 Mobile Simulation
Use this prompt to generate the C++ script for your first required network type.

> **Prompt:** "I have an ns-3 AQM algorithm implemented as a QueueDisc called `hybridAQMv2`. I need an ns-3 C++ simulation script for a **Wireless 802.11 Mobile Ad-hoc Network**.
>
> **Requirements:**
> 1. **Network:** Use `WifiHelper`, `YansWifiPhyHelper`, and `AdhocWifiMac`. Set the standard to 802.11b or 802.11g.
> 2. **Mobility:** Use `RandomWaypointMobilityModel` with speed and bounds as command-line arguments.
> 3. **Traffic:** Use `OnOffApplication` (UDP) to generate traffic. 
> 4. **AQM Integration:** Install `hybridAQMv2` on the `TrafficControlLayer` of the nodes.
> 5. **Command Line Arguments:** Make these variable: `nNodes` (default 20), `nFlows` (default 10), `packetsPerSecond` (default 100), and `nodeSpeed` (default 5m/s).
> 6. **Metrics:** Use `FlowMonitor` to collect: 
>    - Throughput 
>    - End-to-end delay 
>    - Packet Delivery Ratio (PDR) 
>    - Packet Drop Ratio.
> 7. **Energy:** Include `WifiRadioEnergyModel` and `BasicEnergySource` to measure total energy consumption.
> 8. **Output:** Print the results in a single-line CSV format to the console for easy data collection."

---

### Prompt 2: For the 802.15.4 Static Simulation
Use this prompt to generate the script for your second required network type.

> **Prompt:** "I have an ns-3 AQM algorithm implemented as a QueueDisc called hybrid AQM. I need an ns-3 C++ simulation script for a **Wireless 802.15.4 (LR-WPAN) Static Network**.
>
> **Requirements:**
> 1. **Network:** Use `LrWpanHelper` and `StaticMobilityModel`.
> 2. **Topology:** Arrange nodes in a square grid. The side length of the grid should be a command-line argument called `coverageArea`.
> 3. **Traffic:** Use `OnOffApplication` (UDP) and ensure `Ipv4StaticRouting` is used.
> 4. **AQM Integration:** Install `hybridAQMv2` on the nodes' wireless interfaces.
> 5. **Command Line Arguments:** Make these variable: `nNodes` (20-100), `nFlows` (10-50), `packetsPerSecond` (100-500), and `txRangeMultiplier` (to adjust coverage area).
> 6. **Metrics:** Integrate `FlowMonitor` for Throughput, Delay, PDR, and Drop Ratio.
> 7. **Energy:** Use `SimpleDeviceEnergyModel` (standard for 802.15.4 in ns-3) to measure energy consumption.
> 8. **Output:** The script should output the final average metrics to the console in a structured way."

---

### Prompt 3: Automating the Experiments (Python Script)
Since you have to run simulations for 20, 40, 60, 80, and 100 nodes across multiple parameters, you should **not** do it manually. Use this prompt to generate a Python runner.

> **Prompt:** "Write a Python script to automate running my ns-3 simulations. 
> 1. It should run the `wifi-mobile-sim` and `wpan-static-sim` executables.
> 2. It needs to iterate through node counts: [20, 40, 60, 80, 100].
> 3. For each node count, vary:
>    - Flows: [10, 20, 30, 40, 50]
>    - Packets/sec: [100, 200, 300, 400, 500]
>    - Speed (for mobile): [5, 10, 15, 20, 25 m/s]
>    - Coverage (for static): [1x, 2x, 3x, 4x, 5x range]
> 4. The script should capture the console output of each run and save it into a `.csv` file.
> 5. Use the `subprocess` module to run the `./ns3 run ...` commands."

---

### Implementation Tips for VS Code:

1.  **Check Header Files:** When Gemini generates the code, ensure the `#include "ns3/my-custom-aqm.h"` path matches where you actually saved your AQM code.
2.  **Traffic Control:** In ns-3, AQM is typically installed using the `TrafficControlHelper`. Make sure the generated code uses:
    ```cpp
    TrafficControlHelper tch;
    tch.SetRootQueueDisc("ns3::hybridAQMv2");
    tch.Install(devices);
    ```
3.  **FlowMonitor Warning:** FlowMonitor sometimes misses packets if the simulation ends too abruptly. Ask Gemini to "add a small sink time (e.g., 2 seconds) after the applications stop before the simulation ends" to allow late packets to arrive.
4.  **Energy Model:** For 802.15.4, if `SimpleDeviceEnergyModel` isn't found, ask Gemini to use the `AcousticModemEnergyModel` or a basic `LiIonEnergySource` as a substitute.