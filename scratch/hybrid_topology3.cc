/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/* T3: 3 TCP Flows | HybridAQM | Input: bw, latency, queueSize | Rate: unlimited bulk TCP */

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

NS_LOG_COMPONENT_DEFINE("HybridTopology3");

// Topology 3: Three competing flows
// Source1 ─┐
// Source2 ─┼--[AggRouter]--[CoreRouter HybridAQM]-- Destination
// Source3 ─┘

int
main(int argc, char* argv[])
{
    uint64_t bottleneckBandwidth = 10;
    uint32_t latency = 10;
    std::string outputFile = "hybrid_topology3_results.csv";
    uint32_t queueSize = 100;

    CommandLine cmd;
    cmd.AddValue("bandwidth", "Bottleneck link bandwidth in Mbps", bottleneckBandwidth);
    cmd.AddValue("latency", "Link latency in ms", latency);
    cmd.AddValue("queueSize", "Queue size in packets", queueSize);
    cmd.AddValue("outputFile", "Output CSV file", outputFile);
    cmd.Parse(argc, argv);

    uint64_t incomingBandwidth = bottleneckBandwidth * 30; // HIGH PRESSURE: 30x ratio
    uint64_t aggregateBandwidth = bottleneckBandwidth * 5;

    std::cout << "====================================================\n";
    std::cout << "HybridAQM - TOPOLOGY 3: Multi-Source Aggregation\n";
    std::cout << "Algorithm: HybridAQM (CoDel+PIE+RED)\n";
    std::cout << "Bottleneck: " << bottleneckBandwidth << " Mbps, Latency: "
              << latency << " ms\n";
    std::cout << "Aggregate Bandwidth (3 sources): " << aggregateBandwidth
              << " Mbps\n";
    std::cout << "====================================================\n";

    // Nodes: Src1(0), Src2(1), Src3(2), AccessRouter(3), CoreRouter(4), Dest(5)
    NodeContainer nodes;
    nodes.Create(6);

    PointToPointHelper p2pFast, p2pMedium, p2pBottleneck;

    // Fast access links: sources -> access router
    p2pFast.SetDeviceAttribute("DataRate",
                               StringValue(std::to_string(incomingBandwidth) + "Mbps"));
    p2pFast.SetChannelAttribute("Delay", StringValue("2ms"));

    // Medium aggregate link: access router -> core router
    p2pMedium.SetDeviceAttribute("DataRate",
                                 StringValue(std::to_string(aggregateBandwidth) + "Mbps"));
    p2pMedium.SetChannelAttribute("Delay", StringValue("5ms"));

    // Bottleneck: core router -> destination (where HybridAQM lives)
    p2pBottleneck.SetDeviceAttribute("DataRate",
                                     StringValue(std::to_string(bottleneckBandwidth) + "Mbps"));
    p2pBottleneck.SetChannelAttribute("Delay",
                                      StringValue(std::to_string(latency) + "ms"));
    p2pBottleneck.SetQueue("ns3::DropTailQueue", "MaxSize", StringValue("1p"));

    NetDeviceContainer devices1 = p2pFast.Install(nodes.Get(0), nodes.Get(3));
    NetDeviceContainer devices2 = p2pFast.Install(nodes.Get(1), nodes.Get(3));
    NetDeviceContainer devices3 = p2pFast.Install(nodes.Get(2), nodes.Get(3));
    NetDeviceContainer devices4 = p2pMedium.Install(nodes.Get(3), nodes.Get(4));
    NetDeviceContainer devices5 = p2pBottleneck.Install(nodes.Get(4), nodes.Get(5));

    InternetStackHelper stack;
    stack.Install(nodes);

    // HybridAQM on core router's bottleneck outgoing interface
    TrafficControlHelper tch;
    tch.SetRootQueueDisc("ns3::HybridAqmQueueDisc",
                         "MaxSize", StringValue(std::to_string(queueSize) + "p"),
                         "TargetDelay", StringValue("5ms"),
                         "MaxDelay", StringValue("20ms"),
                         "Kp", DoubleValue(0.5),
                         "Ki", DoubleValue(0.1));
    tch.Install(NetDeviceContainer(devices5.Get(0)));

    Ipv4AddressHelper address;
    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces1 = address.Assign(devices1);
    address.SetBase("10.1.2.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces2 = address.Assign(devices2);
    address.SetBase("10.1.3.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces3 = address.Assign(devices3);
    address.SetBase("10.1.4.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces4 = address.Assign(devices4);
    address.SetBase("10.1.5.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces5 = address.Assign(devices5);

    Ipv4GlobalRoutingHelper::PopulateRoutingTables();

    uint16_t port1 = 9, port2 = 10, port3 = 11;
    Ipv4Address destAddress = interfaces5.GetAddress(1, 0);

    // Three bulk TCP flows from three sources
    BulkSendHelper sender1("ns3::TcpSocketFactory",
                           InetSocketAddress(destAddress, port1));
    sender1.SetAttribute("MaxBytes", UintegerValue(0));
    ApplicationContainer app1 = sender1.Install(nodes.Get(0));
    app1.Start(Seconds(0));
    app1.Stop(Seconds(30));

    BulkSendHelper sender2("ns3::TcpSocketFactory",
                           InetSocketAddress(destAddress, port2));
    sender2.SetAttribute("MaxBytes", UintegerValue(0));
    ApplicationContainer app2 = sender2.Install(nodes.Get(1));
    app2.Start(Seconds(0));
    app2.Stop(Seconds(30));

    BulkSendHelper sender3("ns3::TcpSocketFactory",
                           InetSocketAddress(destAddress, port3));
    sender3.SetAttribute("MaxBytes", UintegerValue(0));
    ApplicationContainer app3 = sender3.Install(nodes.Get(2));
    app3.Start(Seconds(0));
    app3.Stop(Seconds(30));

    PacketSinkHelper sink1("ns3::TcpSocketFactory",
                           InetSocketAddress(Ipv4Address::GetAny(), port1));
    ApplicationContainer sinkApp1 = sink1.Install(nodes.Get(5));
    sinkApp1.Start(Seconds(0));
    sinkApp1.Stop(Seconds(30));

    PacketSinkHelper sink2("ns3::TcpSocketFactory",
                           InetSocketAddress(Ipv4Address::GetAny(), port2));
    ApplicationContainer sinkApp2 = sink2.Install(nodes.Get(5));
    sinkApp2.Start(Seconds(0));
    sinkApp2.Stop(Seconds(30));

    PacketSinkHelper sink3("ns3::TcpSocketFactory",
                           InetSocketAddress(Ipv4Address::GetAny(), port3));
    ApplicationContainer sinkApp3 = sink3.Install(nodes.Get(5));
    sinkApp3.Start(Seconds(0));
    sinkApp3.Stop(Seconds(30));

    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    Simulator::Stop(Seconds(30));
    std::cout << "Running simulation for 30 seconds (3-flow aggregation)...\n";
    Simulator::Run();

    // -----------------------------------------------------------------------
    // Collect results
    // -----------------------------------------------------------------------
    monitor->CheckForLostPackets();
    FlowMonitor::FlowStatsContainer stats = monitor->GetFlowStats();

    double totalDelay = 0, totalThroughput = 0, totalLoss = 0;
    int numFlows = 0;
    double flow1Throughput = 0, flow2Throughput = 0, flow3Throughput = 0;

    for (auto& flow : stats)
    {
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
            if (numFlows == 0) flow1Throughput = flowThroughput;
            else if (numFlows == 1) flow2Throughput = flowThroughput;
            else if (numFlows == 2) flow3Throughput = flowThroughput;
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

    // Subtract base propagation: fast(2ms) + medium(5ms) + bottleneck(latency ms)
    double basePropDelay = 7.0 + (double)latency;
    totalDelay = (totalDelay > basePropDelay) ? (totalDelay - basePropDelay) : 0.0;

    // Jain's Fairness Index over 3 flows
    double fairnessIndex = 0;
    if (numFlows >= 3)
    {
        double sumT = flow1Throughput + flow2Throughput + flow3Throughput;
        double sumSq = flow1Throughput * flow1Throughput +
                       flow2Throughput * flow2Throughput +
                       flow3Throughput * flow3Throughput;
        if (sumSq > 0)
            fairnessIndex = (sumT * sumT) / (3.0 * sumSq);
    }

    std::cout << "\n====================================================\n";
    std::cout << "RESULTS - Topology 3 (HybridAQM):\n";
    std::cout << "  Average Queueing Delay : " << totalDelay << " ms\n";
    std::cout << "  Average Throughput     : " << totalThroughput << " Mbps\n";
    std::cout << "  Average Packet Loss    : " << totalLoss << "%\n";
    std::cout << "  Flow1 Throughput       : " << flow1Throughput << " Mbps\n";
    std::cout << "  Flow2 Throughput       : " << flow2Throughput << " Mbps\n";
    std::cout << "  Flow3 Throughput       : " << flow3Throughput << " Mbps\n";
    std::cout << "  Jain's Fairness Index  : " << fairnessIndex << "\n";
    std::cout << "  Number of Flows        : " << numFlows << "\n";
    std::cout << "====================================================\n";

    bool fileExists = std::ifstream(outputFile).good();
    std::ofstream out(outputFile, std::ios::app);
    if (!fileExists)
    {
        out << "Algorithm,Topology,Bandwidth(Mbps),Latency(ms),"
               "QueueSize(packets),AvgQueueDelay(ms),AvgThroughput(Mbps),"
               "AvgLoss(%),FairnessIndex\n";
    }
    out << "HybridAQM,3," << bottleneckBandwidth << "," << latency << ","
        << queueSize << "," << totalDelay << "," << totalThroughput << ","
        << totalLoss << "," << fairnessIndex << "\n";
    out.close();

    std::cout << "Results written to: " << outputFile << "\n";

    Simulator::Destroy();
    std::cout << "Simulation complete.\n";
    return 0;
}
