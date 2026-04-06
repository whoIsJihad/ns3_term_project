/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/* T2: 2 TCP Flows | HybridAQM | Input: bw, latency, queueSize | Rate: unlimited bulk TCP */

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

NS_LOG_COMPONENT_DEFINE("HybridTopology2");

// Topology 2: Two competing flows
// Source1 ─┐
// Source2 ─┼--[Router HybridAQM]-- Destination

int
main(int argc, char* argv[])
{
    uint64_t bottleneckBandwidth = 10;
    uint32_t latency = 10;
    std::string outputFile = "hybrid_topology2_results.csv";
    uint32_t qdiscMaxSizePackets = 100;
    uint32_t queueBackstopPackets = 80;
    double simulationTime = 30.0;
    double accessDelayMs = 2.0;
    uint64_t incomingPressureRatio = 25;
    uint32_t deviceQueueSizePackets = 1;
    double targetDelayMs = 5.0;
    double maxDelayMs = 20.0;
    double kp = 0.5;
    double ki = 0.1;
    double updateIntervalMs = 3.0;
    double observationWindowMs = 50.0;
    double flow2StartTime = 1.0;

    CommandLine cmd;
    cmd.AddValue("bandwidth", "Bottleneck link bandwidth in Mbps", bottleneckBandwidth);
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
    cmd.AddValue("flow2StartTime",
                 "Start time in seconds for the second flow",
                 flow2StartTime);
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
    std::cout << "HybridAQM - TOPOLOGY 2: Dual-Path Competing Flows\n";
    std::cout << "Algorithm: HybridAQM (CoDel+PIE+RED)\n";
    std::cout << "Bottleneck: " << bottleneckBandwidth << " Mbps, Latency: "
              << latency << " ms\n";
    std::cout << "Access Delay: " << accessDelayMs << " ms\n";
    std::cout << "Simulation Time: " << simulationTime << " s\n";
    std::cout << "QueueDisc MaxSize/Backstop: " << qdiscMaxSizePackets << "/"
              << queueBackstopPackets << " packets\n";
    std::cout << "TargetDelay/MaxDelay: " << targetDelayMs << "/" << maxDelayMs
              << " ms\n";
    std::cout << "Kp/Ki: " << kp << "/" << ki << "\n";
    std::cout << "UpdateInterval/ObservationWindow: " << updateIntervalMs << "/"
              << observationWindowMs << " ms\n";
    std::cout << "====================================================\n";

    // Nodes: Src1(0), Src2(1), Router(2), Dest(3)
    NodeContainer nodes;
    nodes.Create(4);

    PointToPointHelper p2pFast, p2pBottleneck;
    p2pFast.SetDeviceAttribute("DataRate",
                               StringValue(std::to_string(incomingBandwidth) + "Mbps"));
    p2pFast.SetChannelAttribute("Delay",
                                StringValue(std::to_string(accessDelayMs) + "ms"));

    p2pBottleneck.SetDeviceAttribute("DataRate",
                                     StringValue(std::to_string(bottleneckBandwidth) + "Mbps"));
    p2pBottleneck.SetChannelAttribute("Delay",
                                      StringValue(std::to_string(latency) + "ms"));
    p2pBottleneck.SetQueue("ns3::DropTailQueue",
                           "MaxSize",
                           StringValue(std::to_string(deviceQueueSizePackets) + "p"));

    NetDeviceContainer devices1 = p2pFast.Install(nodes.Get(0), nodes.Get(2));
    NetDeviceContainer devices2 = p2pFast.Install(nodes.Get(1), nodes.Get(2));
    NetDeviceContainer devices3 = p2pBottleneck.Install(nodes.Get(2), nodes.Get(3));

    InternetStackHelper stack;
    stack.Install(nodes);

    // HybridAQM on router's bottleneck output
    TrafficControlHelper tch;
    tch.SetRootQueueDisc("ns3::HybridAqmV2QueueDisc",
                         "MaxSize",
                         QueueSizeValue(
                             QueueSize(std::to_string(qdiscMaxSizePackets) + "p")),
                         "QueueBackstop", UintegerValue(queueBackstopPackets),
                         "TargetDelay", StringValue(std::to_string(targetDelayMs) + "ms"),
                         "MaxDelay", StringValue(std::to_string(maxDelayMs) + "ms"),
                         "Kp", DoubleValue(kp),
                         "Ki", DoubleValue(ki),
                         "UpdateInterval",
                         StringValue(std::to_string(updateIntervalMs) + "ms"),
                         "ObservationWindow",
                         StringValue(std::to_string(observationWindowMs) + "ms"));
    tch.Install(NetDeviceContainer(devices3.Get(0)));

    Ipv4AddressHelper address;
    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces1 = address.Assign(devices1);
    address.SetBase("10.1.2.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces2 = address.Assign(devices2);
    address.SetBase("10.1.3.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces3 = address.Assign(devices3);

    Ipv4GlobalRoutingHelper::PopulateRoutingTables();

    uint16_t port1 = 9, port2 = 10;
    Ipv4Address destAddress = interfaces3.GetAddress(1, 0);

    // Flow 1
    BulkSendHelper sender1("ns3::TcpSocketFactory",
                           InetSocketAddress(destAddress, port1));
    sender1.SetAttribute("MaxBytes", UintegerValue(0));
    ApplicationContainer app1 = sender1.Install(nodes.Get(0));
    app1.Start(Seconds(0));
    app1.Stop(Seconds(simulationTime));

    // Flow 2 (starts 1s later to simulate joining mid-stream)
    BulkSendHelper sender2("ns3::TcpSocketFactory",
                           InetSocketAddress(destAddress, port2));
    sender2.SetAttribute("MaxBytes", UintegerValue(0));
    ApplicationContainer app2 = sender2.Install(nodes.Get(1));
    app2.Start(Seconds(flow2StartTime));
    app2.Stop(Seconds(simulationTime));

    PacketSinkHelper sink1("ns3::TcpSocketFactory",
                           InetSocketAddress(Ipv4Address::GetAny(), port1));
    ApplicationContainer sinkApp1 = sink1.Install(nodes.Get(3));
    sinkApp1.Start(Seconds(0));
    sinkApp1.Stop(Seconds(simulationTime));

    PacketSinkHelper sink2("ns3::TcpSocketFactory",
                           InetSocketAddress(Ipv4Address::GetAny(), port2));
    ApplicationContainer sinkApp2 = sink2.Install(nodes.Get(3));
    sinkApp2.Start(Seconds(0));
    sinkApp2.Stop(Seconds(simulationTime));

    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    Simulator::Stop(Seconds(simulationTime));
    std::cout << "Running simulation for " << simulationTime << " seconds...\n";
    Simulator::Run();

    // -----------------------------------------------------------------------
    // Collect results
    // -----------------------------------------------------------------------
    monitor->CheckForLostPackets();
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());
    FlowMonitor::FlowStatsContainer stats = monitor->GetFlowStats();

    double totalDelay = 0, totalThroughput = 0, totalLoss = 0;
    int numFlows = 0;
    double flow1Throughput = 0, flow2Throughput = 0;

    for (auto& flow : stats)
    {
        Ipv4FlowClassifier::FiveTuple t = classifier->FindFlow(flow.first);
        // Filter only data flows (dest ports 9 and 10)
        if (t.destinationPort != port1 && t.destinationPort != port2)
        {
            continue;
        }

        if (flow.second.rxPackets > 0)
        {
            totalDelay += flow.second.delaySum.GetMilliSeconds() /
                          (double)flow.second.rxPackets;
        }

        double flowTime = flow.second.timeLastRxPacket.GetSeconds() -
                          flow.second.timeFirstTxPacket.GetSeconds();
        double flowThroughput = 0;
        if (flowTime > 0)
        {
            flowThroughput = (flow.second.rxBytes * 8.0) / flowTime / 1e6;
            totalThroughput += flowThroughput;
            
            // Assign to flow1/flow2 based on port to ensure correct mapping
            if (t.destinationPort == port1) flow1Throughput = flowThroughput;
            else if (t.destinationPort == port2) flow2Throughput = flowThroughput;
        }

        if (flow.second.txPackets > 0)
        {
            totalLoss += (flow.second.txPackets - flow.second.rxPackets) *
                         100.0 / flow.second.txPackets;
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

    // Jain's Fairness Index
    double fairnessIndex = 0;
    if (numFlows >= 2)
    {
        double sumT = flow1Throughput + flow2Throughput;
        double sumSq = flow1Throughput * flow1Throughput +
                       flow2Throughput * flow2Throughput;
        if (sumSq > 0)
            fairnessIndex = (sumT * sumT) / (2.0 * sumSq);
    }

    std::cout << "\n====================================================\n";
    std::cout << "RESULTS - Topology 2 (HybridAQM):\n";
    std::cout << "  Average Queueing Delay : " << totalDelay << " ms\n";
    std::cout << "  Average Throughput     : " << totalThroughput << " Mbps\n";
    std::cout << "  Average Packet Loss    : " << totalLoss << "%\n";
    std::cout << "  Flow1 Throughput       : " << flow1Throughput << " Mbps\n";
    std::cout << "  Flow2 Throughput       : " << flow2Throughput << " Mbps\n";
    std::cout << "  Jain's Fairness Index  : " << fairnessIndex << "\n";
    std::cout << "  Number of Flows        : " << numFlows << "\n";
    std::cout << "====================================================\n";

    bool fileExists = std::ifstream(outputFile).good();
    std::ofstream out(outputFile, std::ios::app);
    if (!fileExists)
    {
        out << "Algorithm,Topology,Bandwidth(Mbps),Latency(ms),"
               "QueueSize(packets),IncomingPressureRatio,AggregatePressureRatio,AvgQueueDelay(ms),AvgThroughput(Mbps),"
               "AvgLoss(%),FairnessIndex\n";
    }
    out << "HybridAQM,2," << bottleneckBandwidth << "," << latency << ","
        << qdiscMaxSizePackets << "," << incomingPressureRatio << ",0,"
        << totalDelay << "," << totalThroughput << ","
        << totalLoss << "," << fairnessIndex << "\n";
    out.close();

    std::cout << "Results written to: " << outputFile << "\n";

    Simulator::Destroy();
    std::cout << "Simulation complete.\n";
    return 0;
}
