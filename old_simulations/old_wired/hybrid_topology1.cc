/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/* T1: 1 TCP Flow | HybridAQM | Input: bw, latency, queueSize | Rate: unlimited bulk TCP */

#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/flow-monitor-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/hybrid-aqm-v2-queue-disc.h"
#include "ns3/traffic-control-module.h"

#include <fstream>
#include <iostream>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("HybridTopology1");

// Topology 1: Single flow
// Source --[Router HybridAQM]-- Destination

int
main(int argc, char* argv[])
{
    uint64_t bottleneckBandwidth = 10; // Mbps
    uint32_t latency = 10;             // ms
    std::string outputFile = "hybrid_topology1_results.csv";
    uint32_t qdiscMaxSizePackets = 100;    // hard queue-disc limit
    uint32_t queueBackstopPackets = 80;    // early-drop backstop threshold
    double simulationTime = 30.0;
    double accessDelayMs = 2.0;
    uint64_t incomingPressureRatio = 20;
    // CRITICAL FIX: Device queue must be small (1-2 pkts) for AQM to see queue build-up!
    // Large 1000 pkt buffer hides congestion from QueueDisc.
    uint32_t deviceQueueSizePackets = 1; 
    double targetDelayMs = 5.0;
    double maxDelayMs = 20.0;
    double kp = 0.5;
    double ki = 0.1;
    double updateIntervalMs = 3.0;
    double observationWindowMs = 50.0;

    CommandLine cmd;
    cmd.AddValue("bandwidth",
                 "Bottleneck link bandwidth in Mbps",
                 bottleneckBandwidth);
    cmd.AddValue("latency", "Link latency in ms", latency);
    cmd.AddValue("queueSize",
                 "[Deprecated alias] Queue-disc hard max size in packets",
                 qdiscMaxSizePackets);
    cmd.AddValue("qdiscMaxSizePackets",
                 "Queue-disc hard max size in packets",
                 qdiscMaxSizePackets);
    cmd.AddValue("queueBackstopPackets",
                 "Backstop threshold in packets for aggressive early-drop boost",
                 queueBackstopPackets);
    cmd.AddValue("simulationTime", "Simulation time in seconds", simulationTime);
    cmd.AddValue("accessDelayMs", "Access link delay in ms", accessDelayMs);
    cmd.AddValue("incomingPressureRatio",
                 "Incoming link bandwidth ratio over bottleneck",
                 incomingPressureRatio);
    cmd.AddValue("deviceQueueSizePackets",
                 "Device queue size in packets on bottleneck link",
                 deviceQueueSizePackets);
    cmd.AddValue("targetDelayMs", "HybridAQM target delay in ms", targetDelayMs);
    cmd.AddValue("maxDelayMs", "HybridAQM max delay in ms", maxDelayMs);
    cmd.AddValue("kp", "HybridAQM proportional gain", kp);
    cmd.AddValue("ki", "HybridAQM integral gain", ki);
    cmd.AddValue("updateIntervalMs",
                 "HybridAQM PI update interval in ms",
                 updateIntervalMs);
    cmd.AddValue("observationWindowMs",
                 "HybridAQM minimum-delay observation window in ms",
                 observationWindowMs);
    cmd.AddValue("outputFile", "Output CSV file", outputFile);
    cmd.Parse(argc, argv);

    if (qdiscMaxSizePackets == 0)
    {
        std::cerr << "Error: qdiscMaxSizePackets must be > 0\n";
        return 1;
    }
    if (queueBackstopPackets >= qdiscMaxSizePackets)
    {
        queueBackstopPackets = qdiscMaxSizePackets - 1;
    }

    uint64_t incomingBandwidth = bottleneckBandwidth * incomingPressureRatio;

    std::cout << "====================================================\n";
    std::cout << "HybridAQM - TOPOLOGY 1: Simple Bottleneck\n";
    std::cout << "Source → [Router with HybridAQM] → Destination\n";
    std::cout << "Incoming Link: " << incomingBandwidth << " Mbps\n";
    std::cout << "Bottleneck Link: " << bottleneckBandwidth << " Mbps\n";
    std::cout << "Latency: " << latency << " ms\n";
    std::cout << "Access Delay: " << accessDelayMs << " ms\n";
    std::cout << "QueueDisc MaxSize: " << qdiscMaxSizePackets << " packets\n";
    std::cout << "Queue Backstop: " << queueBackstopPackets << " packets\n";
    std::cout << "Simulation Time: " << simulationTime << " s\n";
    std::cout << "TargetDelay/MaxDelay: " << targetDelayMs << "/" << maxDelayMs
              << " ms\n";
    std::cout << "Kp/Ki: " << kp << "/" << ki << "\n";
    std::cout << "UpdateInterval/ObservationWindow: " << updateIntervalMs << "/"
              << observationWindowMs << " ms\n";
    std::cout << "Algorithm: HybridAQM (CoDel target + PIE control + RED drop)\n";
    std::cout << "====================================================\n";

    // Create nodes: Source(0) -> Router(1) -> Destination(2)
    NodeContainer nodes;
    nodes.Create(3);

    // Fast access link
    PointToPointHelper p2pFast;
    p2pFast.SetDeviceAttribute(
        "DataRate",
        StringValue(std::to_string(incomingBandwidth) + "Mbps"));
    p2pFast.SetChannelAttribute("Delay",
                                StringValue(std::to_string(accessDelayMs) + "ms"));

    // Bottleneck link (where queue discipline lives)
    PointToPointHelper p2pBottleneck;
    p2pBottleneck.SetDeviceAttribute(
        "DataRate",
        StringValue(std::to_string(bottleneckBandwidth) + "Mbps"));
    p2pBottleneck.SetChannelAttribute("Delay",
                                      StringValue(std::to_string(latency) + "ms"));
    p2pBottleneck.SetQueue("ns3::DropTailQueue",
                           "MaxSize",
                           StringValue(std::to_string(deviceQueueSizePackets) + "p"));

    NetDeviceContainer devices1 = p2pFast.Install(nodes.Get(0), nodes.Get(1));
    NetDeviceContainer devices2 =
        p2pBottleneck.Install(nodes.Get(1), nodes.Get(2));

    InternetStackHelper stack;
    stack.Install(nodes);

    // Install HybridAQM on router's bottleneck outgoing interface
    TrafficControlHelper tch;
    tch.SetRootQueueDisc("ns3::HybridAqmV2QueueDisc",
                         "MaxSize",
                         QueueSizeValue(
                             QueueSize(std::to_string(qdiscMaxSizePackets) + "p")),
                         "QueueBackstop",
                         UintegerValue(queueBackstopPackets),
                         "TargetDelay",
                         StringValue(std::to_string(targetDelayMs) + "ms"),
                         "MaxDelay",
                         StringValue(std::to_string(maxDelayMs) + "ms"),
                         "Kp",
                         DoubleValue(kp),
                         "Ki",
                         DoubleValue(ki),
                         "UpdateInterval",
                         StringValue(std::to_string(updateIntervalMs) + "ms"),
                         "ObservationWindow",
                         StringValue(std::to_string(observationWindowMs) + "ms"));
    tch.Install(NetDeviceContainer(devices2.Get(0)));

    Ipv4AddressHelper address;
    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces1 = address.Assign(devices1);

    address.SetBase("10.1.2.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces2 = address.Assign(devices2);

    Ipv4GlobalRoutingHelper::PopulateRoutingTables();

    uint16_t port = 9;
    Ipv4Address destAddress = interfaces2.GetAddress(1, 0);

    // Bulk TCP sender
    BulkSendHelper sender("ns3::TcpSocketFactory",
                          InetSocketAddress(destAddress, port));
    sender.SetAttribute("MaxBytes", UintegerValue(0));
    ApplicationContainer senderApp = sender.Install(nodes.Get(0));
    senderApp.Start(Seconds(0));
    senderApp.Stop(Seconds(simulationTime));

    // Packet sink receiver
    PacketSinkHelper receiver("ns3::TcpSocketFactory",
                              InetSocketAddress(Ipv4Address::GetAny(), port));
    ApplicationContainer receiverApp = receiver.Install(nodes.Get(2));
    receiverApp.Start(Seconds(0));
    receiverApp.Stop(Seconds(simulationTime));

    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    Simulator::Stop(Seconds(simulationTime));
    std::cout << "Running simulation for " << simulationTime << " seconds...\n";
    Simulator::Run();

    // -----------------------------------------------------------------------
    // Collect & output results
    // -----------------------------------------------------------------------
    monitor->CheckForLostPackets();
    Ptr<Ipv4FlowClassifier> classifier =
        DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());
    FlowMonitor::FlowStatsContainer stats = monitor->GetFlowStats();

    double totalDelay = 0, totalThroughput = 0, totalLoss = 0;
    int numFlows = 0;

    for (auto& flow : stats)
    {
        Ipv4FlowClassifier::FiveTuple t = classifier->FindFlow(flow.first);
        if (t.destinationPort != port)
        {
             // Skip ACK flows
             continue;
        }

        if (flow.second.rxPackets > 0)
        {
            totalDelay += flow.second.delaySum.GetMilliSeconds() /
                          (double)flow.second.rxPackets;
        }

        double flowTime = flow.second.timeLastRxPacket.GetSeconds() -
                          flow.second.timeFirstTxPacket.GetSeconds();
        if (flowTime > 0)
        {
            totalThroughput +=
                (flow.second.rxBytes * 8.0) / flowTime / 1e6;
        }

        if (flow.second.txPackets > 0)
        {
            totalLoss +=
                (flow.second.txPackets - flow.second.rxPackets) * 100.0 /
                flow.second.txPackets;
        }

        numFlows++;
    }

    if (numFlows > 0)
    {
        totalDelay /= numFlows;
        totalThroughput /= numFlows;
        totalLoss /= numFlows;
    }

    // Subtract base propagation delay: fast(accessDelayMs) + bottleneck(latency ms)
    double basePropDelay = accessDelayMs + (double)latency;
    totalDelay = (totalDelay > basePropDelay) ? (totalDelay - basePropDelay) : 0.0;

    std::cout << "\n====================================================\n";
    std::cout << "RESULTS - Topology 1 (HybridAQM):\n";
    std::cout << "  Average Queueing Delay : " << totalDelay << " ms\n";
    std::cout << "  Average Throughput     : " << totalThroughput << " Mbps\n";
    std::cout << "  Average Packet Loss    : " << totalLoss << "%\n";
    std::cout << "  Number of Flows        : " << numFlows << "\n";
    std::cout << "====================================================\n";

    // Write CSV (append)
    bool fileExists = std::ifstream(outputFile).good();
    std::ofstream out(outputFile, std::ios::app);
    if (!fileExists)
    {
        out << "Algorithm,Topology,Bandwidth(Mbps),Latency(ms),"
               "QueueSize(packets),IncomingPressureRatio,AggregatePressureRatio,AvgQueueDelay(ms),AvgThroughput(Mbps),"
               "AvgLoss(%),FairnessIndex\n";
    }
    out << "HybridAQM,1," << bottleneckBandwidth << "," << latency << ","
        << qdiscMaxSizePackets << "," << incomingPressureRatio << ",0,"
        << totalDelay << "," << totalThroughput << ","
        << totalLoss << ",1\n";
    out.close();

    std::cout << "Results written to: " << outputFile << "\n";

    Simulator::Destroy();
    std::cout << "Simulation complete.\n";
    return 0;
}
