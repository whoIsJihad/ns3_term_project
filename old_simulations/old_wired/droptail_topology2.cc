/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/* T2: 2 TCP Flows | DropTail | Input: bw, latency, queueSize | Rate: unlimited bulk TCP */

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

NS_LOG_COMPONENT_DEFINE("DropTailTopology2");

// Topology 2: Two competing flows
// Source1 ─┐
// Source2 ─┼--[Router AQM]-- Destination
// Measures: delay, throughput, loss, Jain's fairness index

int main(int argc, char* argv[])
{
    // ========================================================================
    // SECTION 1: CONFIGURATION VARIABLES
    // ========================================================================
    
    uint64_t bottleneckBandwidth = 10;  // Bottleneck link bandwidth (the parameter)
    uint32_t latency = 10;
    std::string outputFile = "droptail_topology2_results.csv";
    uint32_t queueSize = 100;
    double simulationTime = 30.0;
    uint64_t incomingPressureRatio = 25;
    double accessDelayMs = 2.0;
    double flow2StartTime = 0.0;
    
    // ========================================================================
    // SECTION 2: PARSE COMMAND LINE ARGUMENTS
    // ========================================================================
    
    CommandLine cmd;
    cmd.AddValue("bandwidth", "Bottleneck link bandwidth in Mbps", bottleneckBandwidth);
    cmd.AddValue("latency", "Link latency in ms", latency);
    cmd.AddValue("queueSize", "Queue size in packets", queueSize);
    cmd.AddValue("simulationTime", "Simulation time in seconds", simulationTime);
    cmd.AddValue("incomingPressureRatio", "Incoming link bandwidth ratio over bottleneck", incomingPressureRatio);
    cmd.AddValue("accessDelayMs", "Access link delay in ms", accessDelayMs);
    cmd.AddValue("flow2StartTime", "Flow 2 application start time in seconds", flow2StartTime);
    cmd.AddValue("outputFile", "Output CSV file", outputFile);
    cmd.Parse(argc, argv);
    
    // Calculate link bandwidths based on bottleneck
    uint64_t incomingBandwidth = bottleneckBandwidth * incomingPressureRatio;
    
    // ========================================================================
    // SECTION 3: PRINT SIMULATION INFO
    // ========================================================================
    
    std::cout << "====================================================\n";
    std::cout << "DropTail - TOPOLOGY 2: Dual-Path Competing Flows\n";
    std::cout << "Source1 → [Router] → Destination1\n";
    std::cout << "Source2 → [Router] → Destination2\n";
    std::cout << "Incoming Links: " << incomingBandwidth << " Mbps (fast)\n";
    std::cout << "Bottleneck Link: " << bottleneckBandwidth << " Mbps (slow)\n";
    std::cout << "Latency: " << latency << " ms\n";
    std::cout << "Queue Size: " << queueSize << " packets\n";
    std::cout << "====================================================\n";
    
    // ========================================================================
    // SECTION 4: CREATE NETWORK TOPOLOGY - 4 nodes for dual flows
    // ========================================================================
    
    // Topology:
    // Node 0 = Source1
    // Node 1 = Source2
    // Node 2 = Router (where AQM queues are)
    // Node 3 = Destination (both flows go here for simplicity)
    
    // Note: In topology2, we have two sources competing to reach the router,
    // creating bottleneck at the router's outgoing link
    
    NodeContainer nodes;
    nodes.Create(4);
    
    // ========================================================================
    // SECTION 5: CONFIGURE POINT-TO-POINT LINKS
    // ========================================================================
    
    // --- FAST LINKS (Sources to Router) ---
    PointToPointHelper p2pFast;
    p2pFast.SetDeviceAttribute("DataRate", StringValue(std::to_string(incomingBandwidth) + "Mbps"));
    p2pFast.SetChannelAttribute("Delay", StringValue(std::to_string(accessDelayMs) + "ms"));
    
    // --- BOTTLENECK LINK (Router to Destination) ---
    PointToPointHelper p2pBottleneck;
    p2pBottleneck.SetDeviceAttribute("DataRate", StringValue(std::to_string(bottleneckBandwidth) + "Mbps"));
    p2pBottleneck.SetChannelAttribute("Delay", StringValue(std::to_string(latency) + "ms"));
    p2pBottleneck.SetQueue("ns3::DropTailQueue", "MaxSize", StringValue("1p"));
    
    // ========================================================================
    // SECTION 6: INSTALL LINKS BETWEEN NODES - Topology 2 layout
    // ========================================================================
    
    // Link 1: Source1 (node 0) to Router (node 2) - FAST
    NetDeviceContainer devices1 = p2pFast.Install(nodes.Get(0), nodes.Get(2));
    
    // Link 2: Source2 (node 1) to Router (node 2) - FAST
    NetDeviceContainer devices2 = p2pFast.Install(nodes.Get(1), nodes.Get(2));
    
    // Link 3: Router (node 2) to Destination (node 3) - BOTTLENECK
    // Both flows compete here, creating congestion
    NetDeviceContainer devices3 = p2pBottleneck.Install(nodes.Get(2), nodes.Get(3));
    
    // Combine all devices
    NetDeviceContainer allDevices;
    allDevices.Add(devices1);
    allDevices.Add(devices2);
    allDevices.Add(devices3);
    
    // ========================================================================
    // SECTION 7: INSTALL INTERNET STACK
    // ========================================================================
    
    InternetStackHelper stack;
    stack.Install(nodes);
    
    // ========================================================================
    // SECTION 8: SET UP QUEUE DISCIPLINE - DropTail on all links
    // ========================================================================
    
    TrafficControlHelper tch;
    tch.SetRootQueueDisc("ns3::PfifoFastQueueDisc",
                        "MaxSize", StringValue(std::to_string(queueSize) + "p"));
    // Install ONLY on router's bottleneck outgoing interface
    tch.Install(NetDeviceContainer(devices3.Get(0)));
    
    // ========================================================================
    // SECTION 9: ASSIGN IP ADDRESSES
    // ========================================================================
    
    Ipv4AddressHelper address;
    
    // Link 1: 10.1.1.0/24 (Source1 to Router)
    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces1 = address.Assign(devices1);
    
    // Link 2: 10.1.2.0/24 (Source2 to Router)
    address.SetBase("10.1.2.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces2 = address.Assign(devices2);
    
    // Link 3: 10.1.3.0/24 (Router to Destination)
    address.SetBase("10.1.3.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces3 = address.Assign(devices3);
    
    // ========================================================================
    // SECTION 10: POPULATE ROUTING TABLES
    // ========================================================================
    
    Ipv4GlobalRoutingHelper::PopulateRoutingTables();
    
    // ========================================================================
    // SECTION 11: CREATE APPLICATIONS - Two competing flows
    // ========================================================================
    
    uint16_t port1 = 9;
    uint16_t port2 = 10;
    
    // Get destination IP address
    Ipv4Address destAddress = interfaces3.GetAddress(1, 0);
    
    // --- FLOW 1: Source1 → Destination ---
    BulkSendHelper sender1("ns3::TcpSocketFactory",
                           InetSocketAddress(destAddress, port1));
    sender1.SetAttribute("MaxBytes", UintegerValue(0));
    
    ApplicationContainer senderApp1 = sender1.Install(nodes.Get(0));
    senderApp1.Start(Seconds(0));
    senderApp1.Stop(Seconds(simulationTime));
    
    // --- FLOW 2: Source2 → Destination ---
    BulkSendHelper sender2("ns3::TcpSocketFactory",
                           InetSocketAddress(destAddress, port2));
    sender2.SetAttribute("MaxBytes", UintegerValue(0));
    
    ApplicationContainer senderApp2 = sender2.Install(nodes.Get(1));
    senderApp2.Start(Seconds(flow2StartTime));
    senderApp2.Stop(Seconds(simulationTime));
    
    // --- RECEIVERS (on Destination) ---
    PacketSinkHelper receiver("ns3::TcpSocketFactory",
                              InetSocketAddress(Ipv4Address::GetAny(), port1));
    
    ApplicationContainer receiverApp1 = receiver.Install(nodes.Get(3));
    receiverApp1.Start(Seconds(0));
    receiverApp1.Stop(Seconds(simulationTime));
    
    PacketSinkHelper receiver2("ns3::TcpSocketFactory",
                               InetSocketAddress(Ipv4Address::GetAny(), port2));
    
    ApplicationContainer receiverApp2 = receiver2.Install(nodes.Get(3));
    receiverApp2.Start(Seconds(0));
    receiverApp2.Stop(Seconds(simulationTime));
    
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
    std::cout << "Algorithm: DropTail (FIFO)\n";
    std::cout << "Topology: 2 (Dual-Path Competing Flows)\n";
    std::cout << "Testing fairness between two competing flows...\n";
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
    
    // Store per-flow metrics for fairness analysis
    double flow1Throughput = 0, flow2Throughput = 0;
    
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
            
            // Store individual flow throughputs
            if (numFlows == 0) flow1Throughput = flowThroughput;
            else if (numFlows == 1) flow2Throughput = flowThroughput;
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
    // fast link (accessDelayMs) + bottleneck link (latency ms)
    double basePropDelay = accessDelayMs + (double)latency;
    totalDelay = (totalDelay > basePropDelay) ? (totalDelay - basePropDelay) : 0.0;
    
    // Calculate Jain's Fairness Index for the two flows
    // Fairness = (sum of throughputs)^2 / (n * sum of (throughput^2))
    double fairnessIndex = 0;
    if (numFlows >= 2)
    {
        double sumThroughput = flow1Throughput + flow2Throughput;
        double sumSquared = (flow1Throughput * flow1Throughput) +
                           (flow2Throughput * flow2Throughput);
        if (sumSquared > 0)
        {
            fairnessIndex = (sumThroughput * sumThroughput) / (numFlows * sumSquared);
        }
    }
    
    // ========================================================================
    // SECTION 17: PRINT RESULTS
    // ========================================================================
    
    std::cout << "\n====================================================\n";
    std::cout << "RESULTS - Topology 2:\n";
    std::cout << "  Average Delay: " << totalDelay << " ms\n";
    std::cout << "  Average Throughput: " << totalThroughput << " Mbps\n";
    std::cout << "  Average Packet Loss: " << totalLoss << "%\n";
    std::cout << "  Number of Flows: " << numFlows << "\n";
    std::cout << "  Flow 1 Throughput: " << flow1Throughput << " Mbps\n";
    std::cout << "  Flow 2 Throughput: " << flow2Throughput << " Mbps\n";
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
    out << "DropTail,2," << bottleneckBandwidth << "," << latency << "," << queueSize << "," << incomingPressureRatio << ",0,"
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
