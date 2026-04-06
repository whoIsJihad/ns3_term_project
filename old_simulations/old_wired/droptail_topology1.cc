/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/* T1: 1 TCP Flow | DropTail | Input: bw, latency, queueSize | Rate: unlimited bulk TCP */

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

NS_LOG_COMPONENT_DEFINE("DropTailTopology1");

// Topology 1: Single flow
// Source --[Router AQM]-- Destination

int main(int argc, char* argv[])
{
    // ========================================================================
    // SECTION 1: CONFIGURATION VARIABLES
    // ========================================================================
    
    uint64_t bottleneckBandwidth = 10;  // Bottleneck link bandwidth (the parameter)
    uint32_t latency = 10;
    std::string outputFile = "droptail_topology1_results.csv";
    uint32_t queueSize = 100;
    double simulationTime = 30.0;
    uint64_t incomingPressureRatio = 20;
    double accessDelayMs = 2.0;
    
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
    cmd.AddValue("outputFile", "Output CSV file", outputFile);
    cmd.Parse(argc, argv);
    
    // Calculate link bandwidths based on bottleneck
    uint64_t incomingBandwidth = bottleneckBandwidth * incomingPressureRatio;
    
    // ========================================================================
    // SECTION 3: PRINT SIMULATION INFO
    // ========================================================================
    
    std::cout << "====================================================\n";
    std::cout << "DropTail - TOPOLOGY 1: Simple Bottleneck\n";
    std::cout << "Source → [Router with AQM] → Destination\n";
    std::cout << "Incoming Link: " << incomingBandwidth << " Mbps (fast)\n";
    std::cout << "Bottleneck Link: " << bottleneckBandwidth << " Mbps (slow)\n";
    std::cout << "Latency: " << latency << " ms\n";
    std::cout << "Queue Size: " << queueSize << " packets\n";
    std::cout << "====================================================\n";
    
    // ========================================================================
    // SECTION 4: CREATE NETWORK TOPOLOGY - Simple 3-node bottleneck
    // ========================================================================
    
    // Topology: [Source] --fast link-- [Router] --bottleneck link-- [Destination]
    // Node 0 = Source
    // Node 1 = Router (where AQM queue is)
    // Node 2 = Destination
    
    NodeContainer nodes;
    nodes.Create(3);
    
    // ========================================================================
    // SECTION 5: CONFIGURE POINT-TO-POINT LINKS
    // ========================================================================
    
    // --- FAST LINK (Source to Router) ---
    // Uses incomingPressureRatio"x the bottleneck bandwidth for congestion creation
    PointToPointHelper p2pFast;
    p2pFast.SetDeviceAttribute("DataRate", StringValue(std::to_string(incomingBandwidth) + "Mbps"));
    p2pFast.SetChannelAttribute("Delay", StringValue(std::to_string(accessDelayMs) + "ms"));
    
    // --- BOTTLENECK LINK (Router to Destination) ---
    // This is the main parameter - congestion happens here
    PointToPointHelper p2pBottleneck;
    p2pBottleneck.SetDeviceAttribute("DataRate", StringValue(std::to_string(bottleneckBandwidth) + "Mbps"));
    p2pBottleneck.SetChannelAttribute("Delay", StringValue(std::to_string(latency) + "ms"));
    p2pBottleneck.SetQueue("ns3::DropTailQueue", "MaxSize", StringValue("1p"));
    
    // ========================================================================
    // SECTION 6: INSTALL LINKS BETWEEN NODES - Topology 1 layout
    // ========================================================================
    
    // Link 1: Source (node 0) to Router (node 1) - FAST
    NetDeviceContainer devices1 = p2pFast.Install(nodes.Get(0), nodes.Get(1));
    
    // Link 2: Router (node 1) to Destination (node 2) - BOTTLENECK where queue fills
    NetDeviceContainer devices2 = p2pBottleneck.Install(nodes.Get(1), nodes.Get(2));
    
    // Combine all devices
    NetDeviceContainer allDevices;
    allDevices.Add(devices1);
    allDevices.Add(devices2);
    
    // ========================================================================
    // SECTION 7: INSTALL INTERNET STACK
    // ========================================================================
    
    InternetStackHelper stack;
    stack.Install(nodes);
    
    // ========================================================================
    // SECTION 8: SET UP QUEUE DISCIPLINE - DropTail (PfifoFastQueueDisc)
    // ========================================================================
    
    TrafficControlHelper tch;
    tch.SetRootQueueDisc("ns3::PfifoFastQueueDisc",
                        "MaxSize", StringValue(std::to_string(queueSize) + "p"));
    // Install ONLY on router's bottleneck outgoing interface (where congestion forms)
    tch.Install(NetDeviceContainer(devices2.Get(0)));
    
    // ========================================================================
    // SECTION 9: ASSIGN IP ADDRESSES
    // ========================================================================
    
    Ipv4AddressHelper address;
    
    // First link: 10.1.1.0/24
    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces1 = address.Assign(devices1);
    
    // Second link: 10.1.2.0/24
    address.SetBase("10.1.2.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces2 = address.Assign(devices2);
    
    // ========================================================================
    // SECTION 10: POPULATE ROUTING TABLES
    // ========================================================================
    
    Ipv4GlobalRoutingHelper::PopulateRoutingTables();
    
    // ========================================================================
    // SECTION 11: CREATE APPLICATIONS - Single flow (Source → Destination)
    // ========================================================================
    
    uint16_t port = 9;
    
    // Get destination IP address
    Ipv4Address destAddress = interfaces2.GetAddress(1, 0);
    
    // --- CREATE SENDER (on node 0 = Source) ---
    BulkSendHelper sender("ns3::TcpSocketFactory",
                          InetSocketAddress(destAddress, port));
    sender.SetAttribute("MaxBytes", UintegerValue(0));
    
    ApplicationContainer senderApp = sender.Install(nodes.Get(0));
    senderApp.Start(Seconds(0));
    senderApp.Stop(Seconds(simulationTime));
    
    // --- CREATE RECEIVER (on node 2 = Destination) ---
    PacketSinkHelper receiver("ns3::TcpSocketFactory",
                              InetSocketAddress(Ipv4Address::GetAny(), port));
    
    ApplicationContainer receiverApp = receiver.Install(nodes.Get(2));
    receiverApp.Start(Seconds(0));
    receiverApp.Stop(Seconds(simulationTime));
    
    // ========================================================================
    // SECTION 12: INSTALL FLOW MONITOR
    // ========================================================================
    
    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();
    
    // ========================================================================
    // SECTION 13: RUN SIMULATION
    // ========================================================================
    
    Simulator::Stop(Seconds(simulationTime));
    std::cout << "Running simulation for " <<simulationTime<<" seconds...\n";
    std::cout << "Algorithm: DropTail (FIFO)\n";
    std::cout << "Topology: 1 (Simple Bottleneck)\n";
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
            totalThroughput += (flow.second.rxBytes * 8.0) / flowTime / 1e6;
        }
        
        if (flow.second.txPackets > 0)
        {
            totalLoss += (flow.second.txPackets - flow.second.rxPackets) * 100.0 /
                        flow.second.txPackets;
        }
        
        numFlows++;
    }
    
    // ========================================================================
    // SECTION 16: CALCULATE AVERAGES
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
    
    // ========================================================================
    // SECTION 17: PRINT RESULTS
    // ========================================================================
    
    std::cout << "\n====================================================\n";
    std::cout << "RESULTS - Topology 1:\n";
    std::cout << "  Average Delay: " << totalDelay << " ms\n";
    std::cout << "  Average Throughput: " << totalThroughput << " Mbps\n";
    std::cout << "  Average Packet Loss: " << totalLoss << "%\n";
    std::cout << "  Number of Flows: " << numFlows << "\n";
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
    out << "DropTail,1," << bottleneckBandwidth << "," << latency << "," << queueSize << "," << incomingPressureRatio << ",0,"
        << totalDelay << "," << totalThroughput << "," << totalLoss << ",1\n";
    out.close();
    
    std::cout << "Results written to: " << outputFile << "\n";
    
    // ========================================================================
    // SECTION 19: CLEANUP
    // ========================================================================
    
    Simulator::Destroy();
    std::cout << "Simulation complete.\n";
    
    return 0;
}
