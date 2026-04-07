/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */

#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/flow-monitor-module.h"
#include "ns3/hybrid-aqm-v2-queue-disc.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/traffic-control-module.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("WiredTopology3Unified");

namespace
{
std::string
NormalizeAlgorithm(std::string algorithm)
{
    std::transform(algorithm.begin(), algorithm.end(), algorithm.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });

    if (algorithm == "hybridaqm")
    {
        return "hybrid";
    }
    return algorithm;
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
                   uint64_t bottleneckBandwidthMbps,
                   double bottleneckDelayMs,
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

std::string
NextSubnet(uint32_t& subnetIndex)
{
    // subnetIndex starts at 1. 10.X.Y.0 where X in [0,255], Y in [1,255].
    uint32_t x = subnetIndex / 256;
    uint32_t y = subnetIndex % 256;
    if (y == 0)
    {
        y = 1;
    }
    subnetIndex++;

    std::ostringstream oss;
    oss << "10." << x << "." << y << ".0";
    return oss.str();
}
} // namespace

int
main(int argc, char* argv[])
{
    std::string algorithm = "hybrid";
    uint32_t nNodes = 20;
    uint32_t nFlows = 10;
    uint32_t packetsPerSecond = 100;
    uint32_t packetSize = 1024;
    uint32_t queueSizePackets = 100;

    uint64_t bottleneckBandwidthMbps = 10;
    uint32_t incomingPressureRatio = 20;
    uint32_t aggregatePressureRatio = 6;

    double accessDelayMs = 2.0;
    double mediumDelayMs = 5.0;
    double bottleneckDelayMs = 10.0;

    double appStartTime = 5.0;
    double appStopTime = 15.0;
    double simStopTime = 20.0;

    double aqmRedMinThRatio = 0.25;
    double aqmRedMaxThRatio = 0.75;
    double aqmRedQW = 0.004;
    uint64_t aqmRedLinkBandwidthMbps = 10;
    double aqmRedLinkDelayMs = 10.0;

    double aqmCodelTargetMs = 5.0;
    double aqmCodelIntervalMs = 100.0;

    double aqmPieQueueDelayReferenceMs = 5.0;
    double aqmPieTupdateMs = 16.0;
    double aqmPieA = 0.25;
    double aqmPieB = 2.5;

    double aqmHybridTargetDelayMs = 5.0;
    double aqmHybridMaxDelayMs = 20.0;
    double aqmHybridKp = 0.5;
    double aqmHybridKi = 0.1;
    double aqmHybridUpdateIntervalMs = 3.0;
    double aqmHybridObservationWindowMs = 50.0;
    double aqmHybridBackstopRatio = 0.8;

    const uint16_t basePort = 9000;

    CommandLine cmd;
    cmd.AddValue("algorithm", "Queue algorithm: hybrid, red, codel, pie, droptail", algorithm);
    cmd.AddValue("nNodes", "Number of end hosts (sources + one destination)", nNodes);
    cmd.AddValue("nFlows", "Number of UDP flows", nFlows);
    cmd.AddValue("packetsPerSecond", "Packets per second per flow", packetsPerSecond);
    cmd.AddValue("packetSize", "UDP packet size in bytes", packetSize);
    cmd.AddValue("queueSizePackets", "Queue disc max size in packets", queueSizePackets);
    cmd.AddValue("bandwidth", "Bottleneck bandwidth in Mbps", bottleneckBandwidthMbps);
    cmd.AddValue("incomingPressureRatio",
                 "Per-access-link bandwidth multiplier over bottleneck",
                 incomingPressureRatio);
    cmd.AddValue("aggregatePressureRatio",
                 "Aggregate-link bandwidth multiplier over bottleneck",
                 aggregatePressureRatio);
    cmd.AddValue("accessDelayMs", "Access link delay in ms", accessDelayMs);
    cmd.AddValue("mediumDelayMs", "Aggregation link delay in ms", mediumDelayMs);
    cmd.AddValue("latency", "Bottleneck link delay in ms", bottleneckDelayMs);
    cmd.AddValue("appStartTime", "Application start time in seconds", appStartTime);
    cmd.AddValue("appStopTime", "Application stop time in seconds", appStopTime);
    cmd.AddValue("simStopTime", "Simulation stop time in seconds", simStopTime);

    cmd.AddValue("aqmRedMinThRatio", "RED MinTh ratio of queueSizePackets", aqmRedMinThRatio);
    cmd.AddValue("aqmRedMaxThRatio", "RED MaxTh ratio of queueSizePackets", aqmRedMaxThRatio);
    cmd.AddValue("aqmRedQW", "RED queue weight", aqmRedQW);
    cmd.AddValue("aqmRedLinkBandwidthMbps",
                 "RED LinkBandwidth in Mbps",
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

    algorithm = NormalizeAlgorithm(algorithm);

    if (!IsSupportedAlgorithm(algorithm))
    {
        std::cerr << "Unsupported algorithm: " << algorithm << "\n";
        return 2;
    }

    if (nNodes < 2 || nFlows == 0 || packetSize == 0 || queueSizePackets == 0)
    {
        std::cerr << "Require nNodes>=2, nFlows>0, packetSize>0, queueSizePackets>0\n";
        return 2;
    }

    if (nFlows > static_cast<uint32_t>(65535 - basePort))
    {
        std::cerr << "nFlows exceeds port range\n";
        return 2;
    }

    if (appStopTime <= appStartTime || simStopTime <= appStopTime)
    {
        std::cerr << "Require appStartTime < appStopTime < simStopTime\n";
        return 2;
    }

    if (bottleneckBandwidthMbps == 0 || incomingPressureRatio == 0 || aggregatePressureRatio == 0)
    {
        std::cerr << "Bandwidth and pressure ratios must be positive\n";
        return 2;
    }

    if (aqmRedMinThRatio <= 0.0 || aqmRedMaxThRatio <= 0.0 || aqmRedMaxThRatio <= aqmRedMinThRatio ||
        aqmRedQW <= 0.0 || aqmCodelTargetMs <= 0.0 || aqmCodelIntervalMs <= 0.0 ||
        aqmPieQueueDelayReferenceMs <= 0.0 || aqmPieTupdateMs <= 0.0 || aqmPieA <= 0.0 ||
        aqmPieB <= 0.0 || aqmHybridTargetDelayMs <= 0.0 || aqmHybridMaxDelayMs <= 0.0 ||
        aqmHybridKp <= 0.0 || aqmHybridKi <= 0.0 || aqmHybridUpdateIntervalMs <= 0.0 ||
        aqmHybridObservationWindowMs <= 0.0 || aqmHybridBackstopRatio <= 0.0 ||
        aqmHybridBackstopRatio >= 1.0)
    {
        std::cerr << "Invalid AQM tuning values\n";
        return 2;
    }

    uint32_t senderCount = nNodes - 1;
    uint64_t accessBandwidthMbps = bottleneckBandwidthMbps * incomingPressureRatio;
    uint64_t aggregateBandwidthMbps = bottleneckBandwidthMbps * aggregatePressureRatio;

    // Topology 3 (scaled): many sources -> agg router -> core router -> destination.
    NodeContainer nodes;
    nodes.Create(nNodes + 2);
    uint32_t aggRouterId = nNodes;
    uint32_t coreRouterId = nNodes + 1;
    uint32_t destinationHostId = nNodes - 1;

    PointToPointHelper p2pAccess;
    p2pAccess.SetDeviceAttribute("DataRate", StringValue(std::to_string(accessBandwidthMbps) + "Mbps"));
    p2pAccess.SetChannelAttribute("Delay", StringValue(std::to_string(accessDelayMs) + "ms"));

    PointToPointHelper p2pAggregate;
    p2pAggregate.SetDeviceAttribute("DataRate", StringValue(std::to_string(aggregateBandwidthMbps) + "Mbps"));
    p2pAggregate.SetChannelAttribute("Delay", StringValue(std::to_string(mediumDelayMs) + "ms"));

    PointToPointHelper p2pBottleneck;
    p2pBottleneck.SetDeviceAttribute("DataRate", StringValue(std::to_string(bottleneckBandwidthMbps) + "Mbps"));
    p2pBottleneck.SetChannelAttribute("Delay", StringValue(std::to_string(bottleneckDelayMs) + "ms"));
    p2pBottleneck.SetQueue("ns3::DropTailQueue",
                           "MaxSize",
                           StringValue("1p"));

    std::vector<NetDeviceContainer> accessLinks;
    accessLinks.reserve(senderCount);
    for (uint32_t i = 0; i < senderCount; ++i)
    {
        accessLinks.push_back(p2pAccess.Install(nodes.Get(i), nodes.Get(aggRouterId)));
    }

    NetDeviceContainer aggregateLink = p2pAggregate.Install(nodes.Get(aggRouterId), nodes.Get(coreRouterId));
    NetDeviceContainer bottleneckLink = p2pBottleneck.Install(nodes.Get(coreRouterId), nodes.Get(destinationHostId));

    InternetStackHelper stack;
    stack.Install(nodes);

    TrafficControlHelper tch;
    ConfigureQueueDisc(tch,
                       algorithm,
                       queueSizePackets,
                       bottleneckBandwidthMbps,
                       bottleneckDelayMs,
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
    tch.Install(NetDeviceContainer(bottleneckLink.Get(0)));

    Ipv4AddressHelper address;
    uint32_t subnetIndex = 1;
    for (auto& link : accessLinks)
    {
        address.SetBase(NextSubnet(subnetIndex).c_str(), "255.255.255.0");
        address.Assign(link);
    }

    address.SetBase(NextSubnet(subnetIndex).c_str(), "255.255.255.0");
    address.Assign(aggregateLink);

    address.SetBase(NextSubnet(subnetIndex).c_str(), "255.255.255.0");
    Ipv4InterfaceContainer bottleneckInterfaces = address.Assign(bottleneckLink);

    Ipv4GlobalRoutingHelper::PopulateRoutingTables();

    Ipv4Address destinationAddress = bottleneckInterfaces.GetAddress(1);

    for (uint32_t flowId = 0; flowId < nFlows; ++flowId)
    {
        uint32_t srcId = flowId % senderCount;
        uint16_t port = static_cast<uint16_t>(basePort + flowId);

        OnOffHelper onoff("ns3::UdpSocketFactory", InetSocketAddress(destinationAddress, port));
        onoff.SetAttribute("OnTime", StringValue("ns3::ConstantRandomVariable[Constant=1]"));
        onoff.SetAttribute("OffTime", StringValue("ns3::ConstantRandomVariable[Constant=0]"));
        onoff.SetAttribute("PacketSize", UintegerValue(packetSize));

        uint64_t flowDataRate = static_cast<uint64_t>(packetsPerSecond) * packetSize * 8;
        onoff.SetAttribute("DataRate", DataRateValue(DataRate(flowDataRate)));

        ApplicationContainer srcApp = onoff.Install(nodes.Get(srcId));
        srcApp.Start(Seconds(appStartTime));
        srcApp.Stop(Seconds(appStopTime));

        PacketSinkHelper sink("ns3::UdpSocketFactory", InetSocketAddress(Ipv4Address::GetAny(), port));
        ApplicationContainer sinkApp = sink.Install(nodes.Get(destinationHostId));
        sinkApp.Start(Seconds(0.0));
        sinkApp.Stop(Seconds(simStopTime));
    }

    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    Simulator::Stop(Seconds(simStopTime));
    Simulator::Run();

    monitor->CheckForLostPackets();
    FlowMonitor::FlowStatsContainer stats = monitor->GetFlowStats();
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());
    NS_ABORT_MSG_IF(classifier == nullptr, "Failed to get Ipv4FlowClassifier");

    uint64_t totalRxBytes = 0;
    uint64_t totalRxPackets = 0;
    uint64_t totalTxPackets = 0;
    double totalDelayMs = 0.0;
    uint64_t totalDelaySamples = 0;

    std::vector<double> flowThroughputs;
    flowThroughputs.reserve(nFlows);

    const double appDuration = appStopTime - appStartTime;

    for (const auto& iter : stats)
    {
        Ipv4FlowClassifier::FiveTuple tuple = classifier->FindFlow(iter.first);
        if (tuple.protocol != 17 || tuple.destinationPort < basePort ||
            tuple.destinationPort >= basePort + nFlows)
        {
            continue;
        }

        const FlowMonitor::FlowStats& st = iter.second;
        totalTxPackets += st.txPackets;
        totalRxPackets += st.rxPackets;
        totalRxBytes += st.rxBytes;

        if (st.rxPackets > 0)
        {
            totalDelayMs += st.delaySum.GetSeconds() * 1000.0;
            totalDelaySamples += st.rxPackets;
        }

        double flowThroughput = 0.0;
        if (appDuration > 0.0)
        {
            flowThroughput = (st.rxBytes * 8.0) / (appDuration * 1000.0 * 1000.0);
        }
        flowThroughputs.push_back(flowThroughput);
    }

    double totalThroughputMbps = 0.0;
    if (appDuration > 0.0)
    {
        totalThroughputMbps = (totalRxBytes * 8.0) / (appDuration * 1000.0 * 1000.0);
    }

    double avgDelayMs = 0.0;
    if (totalDelaySamples > 0)
    {
        avgDelayMs = totalDelayMs / static_cast<double>(totalDelaySamples);
    }

    double pdr = 0.0;
    double dropRatio = 0.0;
    if (totalTxPackets > 0)
    {
        pdr = (static_cast<double>(totalRxPackets) * 100.0) / static_cast<double>(totalTxPackets);
        dropRatio = (static_cast<double>(totalTxPackets - totalRxPackets) * 100.0) /
                    static_cast<double>(totalTxPackets);
    }

    // Wireless-only metric in the unified schema.
    double energyConsumedJ = 0.0;

    std::cout << std::fixed << std::setprecision(6)
              << "CSV_RESULT,wired," << algorithm << "," << nNodes << "," << nFlows << ","
              << packetsPerSecond << ",0," << totalThroughputMbps << "," << avgDelayMs << ","
              << pdr << "," << dropRatio << "," << energyConsumedJ << std::endl;

    Simulator::Destroy();
    return 0;
}
