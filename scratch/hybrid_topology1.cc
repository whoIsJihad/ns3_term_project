/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/* T1: 1 TCP Flow | HybridAQM | Input: bw, latency, queueSize | Rate: unlimited bulk TCP */

#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/flow-monitor-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/hybrid-aqm-queue-disc.h"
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
    uint32_t queueSize = 100; // packets

    CommandLine cmd;
    cmd.AddValue("bandwidth",
                 "Bottleneck link bandwidth in Mbps",
                 bottleneckBandwidth);
    cmd.AddValue("latency", "Link latency in ms", latency);
    cmd.AddValue("queueSize", "Queue size in packets", queueSize);
    cmd.AddValue("outputFile", "Output CSV file", outputFile);
    cmd.Parse(argc, argv);

    uint64_t incomingBandwidth = bottleneckBandwidth * 20; // HIGH PRESSURE: 20x ratio

    std::cout << "====================================================\n";
    std::cout << "HybridAQM - TOPOLOGY 1: Simple Bottleneck\n";
    std::cout << "Source → [Router with HybridAQM] → Destination\n";
    std::cout << "Incoming Link: " << incomingBandwidth << " Mbps\n";
    std::cout << "Bottleneck Link: " << bottleneckBandwidth << " Mbps\n";
    std::cout << "Latency: " << latency << " ms\n";
    std::cout << "Queue Size: " << queueSize << " packets\n";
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
    p2pFast.SetChannelAttribute("Delay", StringValue("2ms"));

    // Bottleneck link (where queue discipline lives)
    PointToPointHelper p2pBottleneck;
    p2pBottleneck.SetDeviceAttribute(
        "DataRate",
        StringValue(std::to_string(bottleneckBandwidth) + "Mbps"));
    p2pBottleneck.SetChannelAttribute("Delay",
                                      StringValue(std::to_string(latency) + "ms"));
    p2pBottleneck.SetQueue("ns3::DropTailQueue",
                           "MaxSize",
                           StringValue("1000p"));

    NetDeviceContainer devices1 = p2pFast.Install(nodes.Get(0), nodes.Get(1));
    NetDeviceContainer devices2 =
        p2pBottleneck.Install(nodes.Get(1), nodes.Get(2));

    InternetStackHelper stack;
    stack.Install(nodes);

    // Install HybridAQM on router's bottleneck outgoing interface
    TrafficControlHelper tch;
    tch.SetRootQueueDisc("ns3::HybridAqmQueueDisc",
                         "MaxSize",
                         StringValue(std::to_string(queueSize) + "p"),
                         "TargetDelay",
                         StringValue("5ms"),
                         "MaxDelay",
                         StringValue("20ms"),
                         "Kp",
                         DoubleValue(0.5),
                         "Ki",
                         DoubleValue(0.1));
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
    senderApp.Stop(Seconds(30));

    // Packet sink receiver
    PacketSinkHelper receiver("ns3::TcpSocketFactory",
                              InetSocketAddress(Ipv4Address::GetAny(), port));
    ApplicationContainer receiverApp = receiver.Install(nodes.Get(2));
    receiverApp.Start(Seconds(0));
    receiverApp.Stop(Seconds(30));

    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    Simulator::Stop(Seconds(30));
    std::cout << "Running simulation for 30 seconds...\n";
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

    // Subtract base propagation delay: fast(2ms) + bottleneck(latency ms)
    double basePropDelay = 2.0 + (double)latency;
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
               "QueueSize(packets),AvgQueueDelay(ms),AvgThroughput(Mbps),"
               "AvgLoss(%),FairnessIndex\n";
    }
    out << "HybridAQM,1," << bottleneckBandwidth << "," << latency << ","
        << queueSize << "," << totalDelay << "," << totalThroughput << ","
        << totalLoss << ",1\n";
    out.close();

    std::cout << "Results written to: " << outputFile << "\n";

    Simulator::Destroy();
    std::cout << "Simulation complete.\n";
    return 0;
}
