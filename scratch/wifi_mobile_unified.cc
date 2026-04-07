/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/*
 * WifiMobileUnified
 * -----------------
 * This file runs ONE wireless simulation and prints exactly one CSV_RESULT line.
 *
 * Why this file exists:
 * - Keep all wireless AQM algorithms in one place (hybrid/red/codel/pie/droptail).
 * - Use one consistent metric output format for the Python runner.
 * - Allow mobile mode and static mode from the same code path.
 *
 * Core behavior:
 * 1) Build an 802.11g ad-hoc network.
 * 2) Install mobility (RandomWaypoint if nodeSpeed>0, static if nodeSpeed<=0).
 * 3) Install AODV with tunable route timeout/retries.
 * 4) Install selected queue-disc (single hotspot bottleneck by default).
 * 5) Run UDP OnOff flows and collect FlowMonitor + Energy metrics.
 * 6) Print: CSV_RESULT,wireless,...
 *
 * Important reading note:
 * - packetsPerSecond is per flow. Total offered load can become very high quickly.
 * - For 40-node hotspot scenarios, start with low pps for stable comparisons.
 */
#include "ns3/aodv-module.h"
#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/energy-module.h"
#include "ns3/flow-monitor-module.h"
#include "ns3/internet-module.h"
#include "ns3/mobility-module.h"
#include "ns3/network-module.h"
#include "ns3/traffic-control-module.h"
#include "ns3/wifi-module.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <iomanip>
#include <string>

using namespace ns3;
NS_LOG_COMPONENT_DEFINE("WifiMobileUnified");

namespace
{
std::string
NormalizeAlgorithm(std::string name)
{
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    if (name == "hybridaqm")
    {
        return "hybrid";
    }
    return name;
}

bool
IsSupportedAlgorithm(const std::string& algorithm)
{
    return algorithm == "hybrid" || algorithm == "red" || algorithm == "codel" ||
           algorithm == "pie" || algorithm == "droptail";
}

void
ConfigureQueueDisc(TrafficControlHelper& tch,
                   const std::string& algorithm,
                   uint32_t queueSizePackets,
                   double aqmRedMinThRatio,
                   double aqmRedMaxThRatio,
                   double aqmRedQW,
                   uint64_t aqmRedLinkBandwidthMbps,
                   double aqmRedLinkDelayMs,
                   double aqmCodelTargetMs,
                   double aqmCodelIntervalMs,
                   double aqmPieQueueDelayReferenceMs,
                   double aqmPieTupdateMs,
                   double aqmPieA,
                   double aqmPieB,
                   double aqmHybridTargetDelayMs,
                   double aqmHybridMaxDelayMs,
                   double aqmHybridKp,
                   double aqmHybridKi,
                   double aqmHybridUpdateIntervalMs,
                   double aqmHybridObservationWindowMs,
                   double aqmHybridBackstopRatio)
{
    if (algorithm == "hybrid")
    {
        uint32_t backstop =
            std::max(1u, static_cast<uint32_t>(std::round(queueSizePackets * aqmHybridBackstopRatio)));
        if (backstop >= queueSizePackets)
        {
            backstop = queueSizePackets - 1;
        }

        tch.SetRootQueueDisc("ns3::HybridAqmV2QueueDisc",
                             "MaxSize",
                             QueueSizeValue(QueueSize(std::to_string(queueSizePackets) + "p")),
                             "QueueBackstop",
                             UintegerValue(backstop),
                             "TargetDelay",
                             TimeValue(MilliSeconds(aqmHybridTargetDelayMs)),
                             "MaxDelay",
                             TimeValue(MilliSeconds(aqmHybridMaxDelayMs)),
                             "Kp",
                             DoubleValue(aqmHybridKp),
                             "Ki",
                             DoubleValue(aqmHybridKi),
                             "UpdateInterval",
                             TimeValue(MilliSeconds(aqmHybridUpdateIntervalMs)),
                             "ObservationWindow",
                             TimeValue(MilliSeconds(aqmHybridObservationWindowMs)));
        return;
    }

    if (algorithm == "red")
    {
        double minTh = std::max(2.0, queueSizePackets * aqmRedMinThRatio);
        double maxTh = std::max(minTh + 1.0, queueSizePackets * aqmRedMaxThRatio);
        tch.SetRootQueueDisc("ns3::RedQueueDisc",
                             "MinTh",
                             DoubleValue(minTh),
                             "MaxTh",
                             DoubleValue(maxTh),
                             "QW",
                             DoubleValue(aqmRedQW),
                             "MaxSize",
                             StringValue(std::to_string(queueSizePackets) + "p"),
                             "LinkBandwidth",
                             StringValue(std::to_string(aqmRedLinkBandwidthMbps) + "Mbps"),
                             "LinkDelay",
                             StringValue(std::to_string(aqmRedLinkDelayMs) + "ms"));
        return;
    }

    if (algorithm == "codel")
    {
        tch.SetRootQueueDisc("ns3::CoDelQueueDisc",
                             "MaxSize",
                             StringValue(std::to_string(queueSizePackets) + "p"),
                             "Target",
                             TimeValue(MilliSeconds(aqmCodelTargetMs)),
                             "Interval",
                             TimeValue(MilliSeconds(aqmCodelIntervalMs)));
        return;
    }

    if (algorithm == "pie")
    {
        tch.SetRootQueueDisc("ns3::PieQueueDisc",
                             "QueueDelayReference",
                             TimeValue(MilliSeconds(aqmPieQueueDelayReferenceMs)),
                             "Tupdate",
                             TimeValue(MilliSeconds(aqmPieTupdateMs)),
                             "A",
                             DoubleValue(aqmPieA),
                             "B",
                             DoubleValue(aqmPieB),
                             "MaxSize",
                             StringValue(std::to_string(queueSizePackets) + "p"));
        return;
    }

    tch.SetRootQueueDisc("ns3::FifoQueueDisc",
                         "MaxSize",
                         StringValue(std::to_string(queueSizePackets) + "p"));
}
} // namespace

int
main(int argc, char* argv[])
{
    // -------------------- Section 1: User-tunable defaults --------------------
    std::string algorithm = "red";
    uint32_t nNodes = 20;
    uint32_t nFlows = 10;
    uint32_t packetsPerSecond = 90;
    uint32_t packetSize = 1024;
    uint32_t queueSizePackets = 100;
    uint32_t hotspotNode = 0;
    uint32_t bottleneckReceiver = 1;
    bool singleBottleneck = true;
    double nodeSpeed = 5.0;
    double pauseTime = 0.0;
    double areaSize = 150.0;
    double maxRangeFactor = 1.5;
    double aodvActiveRouteTimeoutS = 15.0;
    uint32_t aodvRreqRetries = 5;
    double initialEnergyJ = 1000000.0;
    double appStartTime = 5.0;
    double appStopTime = 15.0;
    double simStopTime = 20.0;

    double aqmRedMinThRatio = 0.25;
    double aqmRedMaxThRatio = 0.75;
    double aqmRedQW = 0.004;
    uint64_t aqmRedLinkBandwidthMbps = 100;
    double aqmRedLinkDelayMs = 5.0;

    double aqmCodelTargetMs = 5.0;
    double aqmCodelIntervalMs = 50.0;

    double aqmPieQueueDelayReferenceMs = 5.0;
    double aqmPieTupdateMs = 16.0;
    double aqmPieA = 0.25;
    double aqmPieB = 2.5;

    double aqmHybridTargetDelayMs = 5.0;
    double aqmHybridMaxDelayMs = 30.0;
    double aqmHybridKp = 0.4;
    double aqmHybridKi = 0.04;
    double aqmHybridUpdateIntervalMs = 20.0;
    double aqmHybridObservationWindowMs = 100.0;
    double aqmHybridBackstopRatio = 0.8;

    const uint16_t basePort = 9000;

    // -------------------- Section 2: CLI parameters --------------------
    CommandLine cmd;
    cmd.AddValue("algorithm", "AQM algorithm: hybrid, red, codel, pie, droptail", algorithm);
    cmd.AddValue("nNodes", "Number of nodes", nNodes);
    cmd.AddValue("nFlows", "Number of flows", nFlows);
    cmd.AddValue("packetsPerSecond", "Packets per second per flow", packetsPerSecond);
    cmd.AddValue("packetSize", "Packet size in bytes", packetSize);
    cmd.AddValue("queueSizePackets", "Queue limit in packets for queue disc", queueSizePackets);
    cmd.AddValue("singleBottleneck", "If true, all flows originate from hotspotNode", singleBottleneck);
    cmd.AddValue("hotspotNode", "Node id to use as common sender when singleBottleneck=true", hotspotNode);
    cmd.AddValue("bottleneckReceiver",
                 "Node id to use as common receiver when singleBottleneck=true",
                 bottleneckReceiver);
    cmd.AddValue("nodeSpeed", "Node speed (m/s)", nodeSpeed);
    cmd.AddValue("pauseTime", "Pause time for random waypoint (s)", pauseTime);
    cmd.AddValue("areaSize", "Square area side length for node placement (m)", areaSize);
    cmd.AddValue("maxRangeFactor", "Radio max range multiplier over areaSize", maxRangeFactor);
    cmd.AddValue("aodvActiveRouteTimeoutS",
                 "AODV active route timeout in seconds",
                 aodvActiveRouteTimeoutS);
    cmd.AddValue("aodvRreqRetries", "AODV route request retry limit", aodvRreqRetries);
    cmd.AddValue("initialEnergyJ", "Initial battery energy per node (J)", initialEnergyJ);
    cmd.AddValue("appStartTime", "Application start time (s)", appStartTime);
    cmd.AddValue("appStopTime", "Application stop time (s)", appStopTime);
    cmd.AddValue("simStopTime", "Simulation stop time (s)", simStopTime);
    cmd.AddValue("aqmRedMinThRatio", "RED MinTh ratio of queueSizePackets", aqmRedMinThRatio);
    cmd.AddValue("aqmRedMaxThRatio", "RED MaxTh ratio of queueSizePackets", aqmRedMaxThRatio);
    cmd.AddValue("aqmRedQW", "RED queue weight", aqmRedQW);
    cmd.AddValue("aqmRedLinkBandwidthMbps",
                 "RED LinkBandwidth (Mbps) for avg queue estimator",
                 aqmRedLinkBandwidthMbps);
    cmd.AddValue("aqmRedLinkDelayMs", "RED LinkDelay in ms", aqmRedLinkDelayMs);

    cmd.AddValue("aqmCodelTargetMs", "CoDel Target delay in ms", aqmCodelTargetMs);
    cmd.AddValue("aqmCodelIntervalMs", "CoDel Interval in ms", aqmCodelIntervalMs);

    cmd.AddValue("aqmPieQueueDelayReferenceMs",
                 "PIE QueueDelayReference in ms",
                 aqmPieQueueDelayReferenceMs);
    cmd.AddValue("aqmPieTupdateMs", "PIE Tupdate in ms", aqmPieTupdateMs);
    cmd.AddValue("aqmPieA", "PIE A", aqmPieA);
    cmd.AddValue("aqmPieB", "PIE B", aqmPieB);

    cmd.AddValue("aqmHybridTargetDelayMs", "Hybrid TargetDelay in ms", aqmHybridTargetDelayMs);
    cmd.AddValue("aqmHybridMaxDelayMs", "Hybrid MaxDelay in ms", aqmHybridMaxDelayMs);
    cmd.AddValue("aqmHybridKp", "Hybrid Kp", aqmHybridKp);
    cmd.AddValue("aqmHybridKi", "Hybrid Ki", aqmHybridKi);
    cmd.AddValue("aqmHybridUpdateIntervalMs",
                 "Hybrid UpdateInterval in ms",
                 aqmHybridUpdateIntervalMs);
    cmd.AddValue("aqmHybridObservationWindowMs",
                 "Hybrid ObservationWindow in ms",
                 aqmHybridObservationWindowMs);
    cmd.AddValue("aqmHybridBackstopRatio",
                 "Hybrid QueueBackstop ratio of queueSizePackets",
                 aqmHybridBackstopRatio);
    cmd.Parse(argc, argv);

    // -------------------- Section 3: Input validation --------------------

    algorithm = NormalizeAlgorithm(algorithm);
    if (!IsSupportedAlgorithm(algorithm))
    {
        NS_LOG_UNCOND("Invalid algorithm. Use hybrid, red, codel, pie, or droptail.");
        return 1;
    }

    if (nNodes < 2 || nFlows == 0 || packetSize == 0 || queueSizePackets == 0 || hotspotNode >= nNodes ||
        bottleneckReceiver >= nNodes ||
        nFlows > static_cast<uint32_t>(65535 - basePort) || appStopTime <= appStartTime || simStopTime <= appStopTime)
    {
        NS_LOG_UNCOND("Invalid parameters.");
        NS_LOG_UNCOND("Require nNodes>=2, nFlows>0, packetSize>0, queueSizePackets>0,");
        NS_LOG_UNCOND("hotspotNode<nNodes, bottleneckReceiver<nNodes,");
        NS_LOG_UNCOND("nFlows<=(65535-basePort), appStartTime<appStopTime<simStopTime.");
        return 1;
    }

    if (aqmRedMinThRatio <= 0.0 || aqmRedMaxThRatio <= 0.0 || aqmRedMaxThRatio <= aqmRedMinThRatio ||
        aqmRedQW <= 0.0 || aqmCodelTargetMs <= 0.0 || aqmCodelIntervalMs <= 0.0 ||
        aqmPieQueueDelayReferenceMs <= 0.0 || aqmPieTupdateMs <= 0.0 || aqmPieA <= 0.0 ||
        aqmPieB <= 0.0 || aqmHybridTargetDelayMs <= 0.0 || aqmHybridMaxDelayMs <= 0.0 ||
        aqmHybridKp <= 0.0 || aqmHybridKi <= 0.0 || aqmHybridUpdateIntervalMs <= 0.0 ||
        aqmHybridObservationWindowMs <= 0.0 || aqmHybridBackstopRatio <= 0.0 ||
        aqmHybridBackstopRatio >= 1.0 || aodvActiveRouteTimeoutS <= 0.0 ||
        aodvRreqRetries == 0 || initialEnergyJ <= 0.0)
    {
        NS_LOG_UNCOND("Invalid AQM tuning values.");
        return 1;
    }

    // -------------------- Section 4: Node creation --------------------
    NodeContainer nodes;
    nodes.Create(nNodes);

    // -------------------- Section 5: Wi-Fi PHY/MAC --------------------
    WifiHelper wifi;
    wifi.SetStandard(WIFI_STANDARD_80211g);

    // Keep PHY mode fixed for controlled AQM comparisons (reduce rate-adaptation noise).
    wifi.SetRemoteStationManager("ns3::ConstantRateWifiManager",
                                 "DataMode",
                                 StringValue("ErpOfdmRate6Mbps"),
                                 "ControlMode",
                                 StringValue("ErpOfdmRate6Mbps"));

    // Range model controls connectivity density; areaSize and maxRangeFactor are key stability knobs.
    YansWifiPhyHelper wifiPhy;
    YansWifiChannelHelper wifiChannel = YansWifiChannelHelper::Default();
    double maxRange = areaSize * maxRangeFactor;
    if (maxRange < 1.0)
    {
        maxRange = 1.0;
    }
    wifiChannel.AddPropagationLoss("ns3::RangePropagationLossModel", "MaxRange", DoubleValue(maxRange));
    wifiPhy.SetChannel(wifiChannel.Create());
    wifiPhy.Set("TxPowerStart", DoubleValue(18.0));
    wifiPhy.Set("TxPowerEnd", DoubleValue(18.0));

    WifiMacHelper wifiMac;
    wifiMac.SetType("ns3::AdhocWifiMac");
    NetDeviceContainer devices = wifi.Install(wifiPhy, wifiMac, nodes);

    // -------------------- Section 6: Mobility --------------------
    MobilityHelper mobility;
    ObjectFactory pos;
    pos.SetTypeId("ns3::RandomRectanglePositionAllocator");
    std::string areaMax = std::to_string(areaSize);
    pos.Set("X", StringValue("ns3::UniformRandomVariable[Min=0.0|Max=" + areaMax + "]"));
    pos.Set("Y", StringValue("ns3::UniformRandomVariable[Min=0.0|Max=" + areaMax + "]"));
    Ptr<PositionAllocator> positionAllocator = pos.Create()->GetObject<PositionAllocator>();
    mobility.SetPositionAllocator(positionAllocator);

    // nodeSpeed<=0 gives static topology (useful for bonus/static analysis).
    if (nodeSpeed <= 0.0)
    {
        mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    }
    
    else
    {
        std::string speedStr = "ns3::ConstantRandomVariable[Constant=" + std::to_string(nodeSpeed) + "]";
        std::string pauseStr = "ns3::ConstantRandomVariable[Constant=" + std::to_string(pauseTime) + "]";
        mobility.SetMobilityModel("ns3::RandomWaypointMobilityModel",
                                  "Speed",
                                  StringValue(speedStr),
                                  "Pause",
                                  StringValue(pauseStr),
                                  "PositionAllocator",
                                  PointerValue(positionAllocator));
    }
    mobility.Install(nodes);

    // -------------------- Section 7: Routing --------------------
    // These two knobs reduce route-loss under congestion/mobility.
    AodvHelper aodv;
    aodv.Set("ActiveRouteTimeout", TimeValue(Seconds(aodvActiveRouteTimeoutS)));
    aodv.Set("RreqRetries", UintegerValue(aodvRreqRetries));
    InternetStackHelper stack;
    stack.SetRoutingHelper(aodv);
    stack.Install(nodes);

    // -------------------- Section 8: Queue-disc install --------------------
    TrafficControlHelper tch;
    ConfigureQueueDisc(tch,
                       algorithm,
                       queueSizePackets,
                       aqmRedMinThRatio,
                       aqmRedMaxThRatio,
                       aqmRedQW,
                       aqmRedLinkBandwidthMbps,
                       aqmRedLinkDelayMs,
                       aqmCodelTargetMs,
                       aqmCodelIntervalMs,
                       aqmPieQueueDelayReferenceMs,
                       aqmPieTupdateMs,
                       aqmPieA,
                       aqmPieB,
                       aqmHybridTargetDelayMs,
                       aqmHybridMaxDelayMs,
                       aqmHybridKp,
                       aqmHybridKi,
                       aqmHybridUpdateIntervalMs,
                       aqmHybridObservationWindowMs,
                       aqmHybridBackstopRatio);

    // Hotspot mode installs queue-disc only at one sender device to emulate one bottleneck point.
    NetDeviceContainer queueDevices;
    if (singleBottleneck)
    {
        queueDevices.Add(devices.Get(hotspotNode));
    }
    else
    {
        queueDevices = devices;
    }

    QueueDiscContainer qdiscs = tch.Install(queueDevices);
    NS_ABORT_MSG_IF(qdiscs.GetN() != queueDevices.GetN(), "Queue disc installation failed on one or more devices");

    // -------------------- Section 9: IP addressing --------------------

    Ipv4AddressHelper address;
    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces = address.Assign(devices);

    // -------------------- Section 10: Energy accounting --------------------
    // Large default energy ensures results represent congestion/routing behavior, not battery depletion artifacts.
    BasicEnergySourceHelper basicSourceHelper;
    basicSourceHelper.Set("BasicEnergySourceInitialEnergyJ", DoubleValue(initialEnergyJ));
    energy::EnergySourceContainer sources = basicSourceHelper.Install(nodes);
    WifiRadioEnergyModelHelper radioEnergyHelper;
    radioEnergyHelper.Install(devices, sources);

    // -------------------- Section 11: Traffic generation --------------------

    for (uint32_t i = 0; i < nFlows; ++i)
    {
        uint32_t srcId = i % nNodes;
        uint32_t dstId = (i + 1) % nNodes;

        if (singleBottleneck)
        {
            srcId = hotspotNode;
            dstId = bottleneckReceiver;
            if (dstId == srcId)
            {
                dstId = (dstId + 1) % nNodes;
            }
        }

        uint16_t flowPort = static_cast<uint16_t>(basePort + i);

        // Constant On/Off traffic keeps offered load easy to reason about.
        OnOffHelper onoff("ns3::UdpSocketFactory", InetSocketAddress(interfaces.GetAddress(dstId), flowPort));
        onoff.SetAttribute("OnTime", StringValue("ns3::ConstantRandomVariable[Constant=1]"));
        onoff.SetAttribute("OffTime", StringValue("ns3::ConstantRandomVariable[Constant=0]"));
        onoff.SetAttribute("PacketSize", UintegerValue(packetSize));

        // Offered rate per flow = pps * packetSize * 8.
        uint64_t flowDataRate = static_cast<uint64_t>(packetsPerSecond) * packetSize * 8;
        onoff.SetAttribute("DataRate", DataRateValue(DataRate(flowDataRate)));


        
        ApplicationContainer apps = onoff.Install(nodes.Get(srcId));
        apps.Start(Seconds(appStartTime));
        apps.Stop(Seconds(appStopTime));

        PacketSinkHelper sink("ns3::UdpSocketFactory", InetSocketAddress(Ipv4Address::GetAny(), flowPort));
        ApplicationContainer sinkApps = sink.Install(nodes.Get(dstId));
        sinkApps.Start(Seconds(0.0));
        sinkApps.Stop(Seconds(simStopTime));
    }

    // -------------------- Section 12: Simulation + metrics --------------------
    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    Simulator::Stop(Seconds(simStopTime));
    Simulator::Run();

    monitor->CheckForLostPackets();
    FlowMonitor::FlowStatsContainer stats = monitor->GetFlowStats();
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());
    NS_ABORT_MSG_IF(classifier == nullptr, "Failed to get Ipv4FlowClassifier");

    uint64_t totalRxBytes = 0;
    double totalDelayMs = 0.0;
    uint64_t totalDelaySamples = 0;
    uint64_t rxPackets = 0;
    uint64_t txPackets = 0;
    double appDuration = appStopTime - appStartTime;

    for (auto const& iter : stats)
    {
        Ipv4FlowClassifier::FiveTuple tuple = classifier->FindFlow(iter.first);

        if (tuple.protocol != 17 || tuple.destinationPort < basePort || tuple.destinationPort >= basePort + nFlows)
        {
            continue;
        }

        txPackets += iter.second.txPackets;
        rxPackets += iter.second.rxPackets;
        totalRxBytes += iter.second.rxBytes;

        if (iter.second.rxPackets > 0)
        {
            totalDelayMs += iter.second.delaySum.GetSeconds() * 1000.0;
            totalDelaySamples += iter.second.rxPackets;
        }
    }

    double totalThroughputMbps = appDuration > 0.0 ? totalRxBytes * 8.0 / (appDuration * 1000.0 * 1000.0) : 0.0;
    double avgDelayMs = totalDelaySamples > 0 ? totalDelayMs / static_cast<double>(totalDelaySamples) : 0.0;
    double pdr = txPackets > 0 ? static_cast<double>(rxPackets) * 100.0 / static_cast<double>(txPackets) : 0.0;
    double dropRatio = txPackets > 0 ? static_cast<double>(txPackets - rxPackets) * 100.0 / static_cast<double>(txPackets) : 0.0;

    // Total energy consumed across all nodes.
    double totalEnergyConsumedJ = 0.0;
    for (uint32_t i = 0; i < sources.GetN(); ++i)
    {
        Ptr<energy::BasicEnergySource> source = DynamicCast<energy::BasicEnergySource>(sources.Get(i));
        if (source)
        {
            double consumed = initialEnergyJ - source->GetRemainingEnergy();
            if (consumed > 0.0)
            {
                totalEnergyConsumedJ += consumed;
            }
        }
    }

    // -------------------- Section 13: Unified output line --------------------
    std::cout << std::fixed << std::setprecision(6)
              << "CSV_RESULT,wireless," << algorithm << "," << nNodes << "," << nFlows << "," << packetsPerSecond
              << "," << nodeSpeed << "," << totalThroughputMbps << "," << avgDelayMs << "," << pdr << ","
              << dropRatio << "," << totalEnergyConsumedJ << std::endl;

    Simulator::Destroy();
    return 0;
}
