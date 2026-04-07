/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/*
 * RED (Random Early Detection) Queue Management Simulator - Topology 3: Multi-Source Aggregation
 * Source1 → AggRouter → CoreRouter with RED → Destination
 * Source2 → AggRouter → CoreRouter with RED → Destination
 * Source3 → AggRouter → CoreRouter with RED → Destination
 */

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/flow-monitor-module.h"
#include "ns3/traffic-control-module.h"
#include <fstream>
#include <iostream>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("REDTopology3");

// Topology 3: Three competing flows
// Source1 ─┐
// Source2 ─┼--[AggRouter]--[CoreRouter RED]-- Destination
// Source3 ─┘
// Why This Topology:
//   - PRINCIPLE: Tests RED's stability and fairness under high multiplexing
//   - Three sources stress-test the queue management
//   - RED should maintain stable performance under high load
//   - Fairness should be high (close to 1.0)
//   - Delay should remain controlled despite 3 competing flows
//
// ============================================================================

int main(int argc, char* argv[])
{
    // ========================================================================
    // SECTION 1: CONFIGURATION VARIABLES
    // ========================================================================
    
    uint64_t bottleneckBandwidth = 10;
    uint32_t latency = 10;
    std::string outputFile = "red_topology3_results.csv";
    uint32_t queueSize = 100;
    double simulationTime = 30.0;
    uint64_t incomingPressureRatio = 30;
    uint64_t aggregatePressureRatio = 5;
    double accessDelayMs = 2.0;
    double mediumDelayMs = 5.0;
    double flow2StartTime = 0.0;
    double flow3StartTime = 0.0;
    
    // ========================================================================
    // SECTION 2: PARSE COMMAND LINE ARGUMENTS
    // ========================================================================
    
    CommandLine cmd;
    cmd.AddValue("bandwidth", "Bottleneck link bandwidth in Mbps", bottleneckBandwidth);
    cmd.AddValue("latency", "Link latency in ms", latency);
    cmd.AddValue("queueSize", "Queue size in packets", queueSize);
    cmd.AddValue("simulationTime", "Simulation time in seconds", simulationTime);
    cmd.AddValue("incomingPressureRatio", "Incoming access-link bandwidth ratio over bottleneck", incomingPressureRatio);
    cmd.AddValue("aggregatePressureRatio", "Aggregate-link bandwidth ratio over bottleneck", aggregatePressureRatio);
    cmd.AddValue("accessDelayMs", "Access link delay in ms", accessDelayMs);
    cmd.AddValue("mediumDelayMs", "Aggregate link delay in ms", mediumDelayMs);
    cmd.AddValue("flow2StartTime", "Flow 2 application start time in seconds", flow2StartTime);
    cmd.AddValue("flow3StartTime", "Flow 3 application start time in seconds", flow3StartTime);
    cmd.AddValue("outputFile", "Output CSV file", outputFile);
    cmd.Parse(argc, argv);
    
    // Calculate link bandwidths based on bottleneck
    uint64_t incomingBandwidth = bottleneckBandwidth * incomingPressureRatio;
    uint64_t aggregateBandwidth = bottleneckBandwidth * aggregatePressureRatio;
    
    // ========================================================================
    // SECTION 3: PRINT SIMULATION INFO
    // ========================================================================
    
    std::cout << "====================================================\n";
    std::cout << "RED - TOPOLOGY 3: Multi-Source Aggregation\n";
    std::cout << "Source1 ─┐\n";
    std::cout << "Source2 ─┼→ [AggRouter] → [CoreRouter with RED] → Destination\n";
    std::cout << "Source3 ─┘\n";
    std::cout << "Incoming Links: " << incomingBandwidth << " Mbps (fast)\n";
    std::cout << "Aggregate Link: " << aggregateBandwidth << " Mbps (medium)\n";
    std::cout << "Bottleneck Link: " << bottleneckBandwidth << " Mbps (slow)\n";
    std::cout << "Latency: " << latency << " ms\n";
    std::cout << "Queue Size: " << queueSize << " packets\n";
    std::cout << "Algorithm: RED (Random Early Detection)\n";
    std::cout << "====================================================\n";
    
    // ========================================================================
    // SECTION 4: CREATE NETWORK TOPOLOGY
    // ========================================================================
    
    NodeContainer nodes;
    nodes.Create(6);
    
    // ========================================================================
    // SECTION 5: CONFIGURE POINT-TO-POINT LINKS
    // ========================================================================
    
    PointToPointHelper p2pFast;
    p2pFast.SetDeviceAttribute("DataRate", StringValue(std::to_string(incomingBandwidth) + "Mbps"));
    p2pFast.SetChannelAttribute("Delay", StringValue(std::to_string(accessDelayMs) + "ms"));
    
    PointToPointHelper p2pMedium;
    p2pMedium.SetDeviceAttribute("DataRate", StringValue(std::to_string(aggregateBandwidth) + "Mbps"));
    p2pMedium.SetChannelAttribute("Delay", StringValue(std::to_string(mediumDelayMs) + "ms"));
    
    PointToPointHelper p2pBottleneck;
    p2pBottleneck.SetDeviceAttribute("DataRate", StringValue(std::to_string(bottleneckBandwidth) + "Mbps"));
    p2pBottleneck.SetChannelAttribute("Delay", StringValue(std::to_string(latency) + "ms"));
    p2pBottleneck.SetQueue("ns3::DropTailQueue", "MaxSize", StringValue("1p"));
    
    // ========================================================================
    // SECTION 6: INSTALL LINKS BETWEEN NODES
    // ========================================================================
    
    NetDeviceContainer devices1 = p2pFast.Install(nodes.Get(0), nodes.Get(3));
    NetDeviceContainer devices2 = p2pFast.Install(nodes.Get(1), nodes.Get(3));
    NetDeviceContainer devices3 = p2pFast.Install(nodes.Get(2), nodes.Get(3));
    NetDeviceContainer devices4 = p2pMedium.Install(nodes.Get(3), nodes.Get(4));
    NetDeviceContainer devices5 = p2pBottleneck.Install(nodes.Get(4), nodes.Get(5));
    
    NetDeviceContainer allDevices;
    allDevices.Add(devices1);
    allDevices.Add(devices2);
    allDevices.Add(devices3);
    allDevices.Add(devices4);
    allDevices.Add(devices5);
    
    // ========================================================================
    // SECTION 7: INSTALL INTERNET STACK
    // ========================================================================
    
    InternetStackHelper stack;
    stack.Install(nodes);
    
    // ========================================================================
    // SECTION 8: SET UP QUEUE DISCIPLINE - RED
    // ========================================================================
    
    TrafficControlHelper tch;
    tch.SetRootQueueDisc("ns3::RedQueueDisc",
                        "MinTh", DoubleValue(queueSize * 0.25),
                        "MaxTh", DoubleValue(queueSize * 0.75),
                        "MaxSize", StringValue(std::to_string(queueSize) + "p"),
                        "LinkBandwidth", StringValue(std::to_string(bottleneckBandwidth) + "Mbps"),
                        "LinkDelay", StringValue(std::to_string(latency) + "ms"));
    
    // Install ONLY on core router's bottleneck outgoing interface
    tch.Install(NetDeviceContainer(devices5.Get(0)));
    
    // ========================================================================
    // SECTION 9: ASSIGN IP ADDRESSES
    // ========================================================================
    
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
    
    // ========================================================================
    // SECTION 10: POPULATE ROUTING TABLES
    // ========================================================================
    
    Ipv4GlobalRoutingHelper::PopulateRoutingTables();
    
    // ========================================================================
    // SECTION 11: CREATE APPLICATIONS
    // ========================================================================
    
    uint16_t port1 = 9;
    uint16_t port2 = 10;
    uint16_t port3 = 11;
    
    Ipv4Address destAddress = interfaces5.GetAddress(1, 0);
    
    BulkSendHelper sender1("ns3::TcpSocketFactory",
                           InetSocketAddress(destAddress, port1));
    sender1.SetAttribute("MaxBytes", UintegerValue(0));
    
    ApplicationContainer senderApp1 = sender1.Install(nodes.Get(0));
    senderApp1.Start(Seconds(0));
    senderApp1.Stop(Seconds(simulationTime));
    
    BulkSendHelper sender2("ns3::TcpSocketFactory",
                           InetSocketAddress(destAddress, port2));
    sender2.SetAttribute("MaxBytes", UintegerValue(0));
    
    ApplicationContainer senderApp2 = sender2.Install(nodes.Get(1));
    senderApp2.Start(Seconds(flow2StartTime));
    senderApp2.Stop(Seconds(simulationTime));
    
    BulkSendHelper sender3("ns3::TcpSocketFactory",
                           InetSocketAddress(destAddress, port3));
    sender3.SetAttribute("MaxBytes", UintegerValue(0));
    
    ApplicationContainer senderApp3 = sender3.Install(nodes.Get(2));
    senderApp3.Start(Seconds(flow3StartTime));
    senderApp3.Stop(Seconds(simulationTime));
    
    PacketSinkHelper receiver1("ns3::TcpSocketFactory",
                               InetSocketAddress(Ipv4Address::GetAny(), port1));
    ApplicationContainer receiverApp1 = receiver1.Install(nodes.Get(5));
    receiverApp1.Start(Seconds(0));
    receiverApp1.Stop(Seconds(simulationTime));
    
    PacketSinkHelper receiver2("ns3::TcpSocketFactory",
                               InetSocketAddress(Ipv4Address::GetAny(), port2));
    ApplicationContainer receiverApp2 = receiver2.Install(nodes.Get(5));
    receiverApp2.Start(Seconds(0));
    receiverApp2.Stop(Seconds(simulationTime));
    
    PacketSinkHelper receiver3("ns3::TcpSocketFactory",
                               InetSocketAddress(Ipv4Address::GetAny(), port3));
    ApplicationContainer receiverApp3 = receiver3.Install(nodes.Get(5));
    receiverApp3.Start(Seconds(0));
    receiverApp3.Stop(Seconds(simulationTime));
    
    // ========================================================================
    // SECTION 12: INSTALL FLOW MONITOR
    // ========================================================================
    
    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();
    
    // ========================================================================
    // SECTION 13: RUN SIMULATION
    // ========================================================================
    
    Simulator::Stop(Seconds(simulationTime));
    std::cout << "Running simulation for " << simulationTime << " seconds...\n";
    std::cout << "Algorithm: RED (Random Early Detection)\n";
    std::cout << "Topology: 3 (Multi-Source Aggregation)\n";
    std::cout << "Testing stability under 3 competing flows...\n";
    Simulator::Run();
    
    // ========================================================================
    // SECTION 14: COLLECT STATISTICS
    // ========================================================================
    
    monitor->CheckForLostPackets();
    Ptr<Ipv4FlowClassifier> classifier =
        DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());
    FlowMonitor::FlowStatsContainer stats = monitor->GetFlowStats();
    
    // ========================================================================
    // SECTION 15: CALCULATE AVERAGE METRICS
    // ========================================================================
    
    double totalDelay = 0;
    double totalThroughput = 0;
    double totalLoss = 0;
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
            totalLoss += (flow.second.txPackets - flow.second.rxPackets) * 100.0 /
                        flow.second.txPackets;
        }
        
        numFlows++;
    }
    
    // ========================================================================
    // SECTION 16: CALCULATE AVERAGES AND FAIRNESS
    // ========================================================================
    
    if (numFlows > 0)
    {
        totalDelay /= numFlows;
        totalThroughput /= numFlows;
        totalLoss /= numFlows;
    }
    // Subtract base propagation delay to isolate queueing delay
    // fast links + medium link + bottleneck link latency
    double basePropDelay = accessDelayMs + mediumDelayMs + (double)latency;
    totalDelay = (totalDelay > basePropDelay) ? (totalDelay - basePropDelay) : 0.0;
    
    double fairnessIndex = 0;
    if (numFlows >= 3)
    {
        double sumThroughput = flow1Throughput + flow2Throughput + flow3Throughput;
        double sumSquared = (flow1Throughput * flow1Throughput) +
                           (flow2Throughput * flow2Throughput) +
                           (flow3Throughput * flow3Throughput);
        if (sumSquared > 0)
        {
            fairnessIndex = (sumThroughput * sumThroughput) / (numFlows * sumSquared);
        }
    }
    
    // ========================================================================
    // SECTION 17: PRINT RESULTS
    // ========================================================================
    
    std::cout << "\n====================================================\n";
    std::cout << "RESULTS - Topology 3 (RED):\n";
    std::cout << "  Average Delay: " << totalDelay << " ms\n";
    std::cout << "  Average Throughput: " << totalThroughput << " Mbps\n";
    std::cout << "  Average Packet Loss: " << totalLoss << "%\n";
    std::cout << "  Number of Flows: " << numFlows << "\n";
    std::cout << "  Flow 1 Throughput: " << flow1Throughput << " Mbps\n";
    std::cout << "  Flow 2 Throughput: " << flow2Throughput << " Mbps\n";
    std::cout << "  Flow 3 Throughput: " << flow3Throughput << " Mbps\n";
    std::cout << "  Jain's Fairness Index: " << fairnessIndex << "\n";
    std::cout << "====================================================\n";
    
    // ========================================================================
    // SECTION 18: WRITE RESULTS TO CSV FILE
    // ========================================================================
    
    std::ifstream existingFile(outputFile);
    bool writeHeader = !existingFile.good() ||
                       existingFile.peek() == std::ifstream::traits_type::eof();
    existingFile.close();

    std::ofstream out(outputFile, std::ios::app);
    if (writeHeader)
    {
        out << "Algorithm,Topology,Bandwidth(Mbps),Latency(ms),QueueSize(packets),"
            << "IncomingPressureRatio,AggregatePressureRatio,AvgQueueDelay(ms),AvgThroughput(Mbps),AvgLoss(%),FairnessIndex\n";
    }
    out << "RED,3," << bottleneckBandwidth << "," << latency << "," << queueSize << "," << incomingPressureRatio << "," << aggregatePressureRatio << ","
        << totalDelay << "," << totalThroughput << "," << totalLoss << ","
        << fairnessIndex << "\n";
    out.close();
    
    std::cout << "Results written to: " << outputFile << "\n";
    
    // ========================================================================
    // SECTION 19: CLEANUP
    // ========================================================================
    
    Simulator::Destroy();
    std::cout << "Simulation complete.\n";
    
    return 0;
}
