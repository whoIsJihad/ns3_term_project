/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/*
 * DropTail Queue Management Simulator
 * Tests basic FIFO queue without any intelligent dropping
 */

// ============================================================================
// INCLUDES - Bring in NS3 modules we need
// ============================================================================

#include "ns3/core-module.h"              // Core NS3 stuff (logging, command line)
#include "ns3/network-module.h"           // Network basics (nodes, channels)
#include "ns3/internet-module.h"          // IP stack
#include "ns3/point-to-point-module.h"    // P2P links
#include "ns3/applications-module.h"      // Apps like BulkSend, PacketSink
#include "ns3/flow-monitor-module.h"      // Measure network performance
#include "ns3/traffic-control-module.h"   // Queue management algorithms
#include <fstream>                        // Write to files
#include <iostream>                       // Print to console

// ============================================================================
// USE NS3 NAMESPACE
// ============================================================================

using namespace ns3;

// ============================================================================
// LOGGING - Set up component identifier for debug messages
// ============================================================================

NS_LOG_COMPONENT_DEFINE("DropTailSim");

// ============================================================================
// MAIN FUNCTION
// ============================================================================

int main(int argc, char* argv[])
{
    // ========================================================================
    // SECTION 1: CONFIGURATION VARIABLES - What we can change via command line
    // ========================================================================
    
    uint64_t bandwidth = 10;                    // Link speed in Mbps
    uint32_t latency = 10;                      // Link delay in ms
    std::string outputFile = "droptail_results.csv";  // Where to save results
    uint32_t queueSize = 100;                   // Queue size in packets
    
    // ========================================================================
    // SECTION 2: PARSE COMMAND LINE ARGUMENTS
    // ========================================================================
    
    CommandLine cmd;
    // Allow user to override defaults from terminal like: ./ns3 run "droptail_sim --bandwidth=20"
    cmd.AddValue("bandwidth", "Link bandwidth in Mbps", bandwidth);
    cmd.AddValue("latency", "Link latency in ms", latency);
    cmd.AddValue("queueSize", "Queue size in packets", queueSize);
    cmd.AddValue("outputFile", "Output CSV file", outputFile);
    cmd.Parse(argc, argv);
    
    // ========================================================================
    // SECTION 3: PRINT SIMULATION INFO
    // ========================================================================
    
    std::cout << "====================================================\n";
    std::cout << "DropTail Queue Management Simulator\n";
    std::cout << "Bandwidth: " << bandwidth << " Mbps\n";
    std::cout << "Latency: " << latency << " ms\n";
    std::cout << "Queue Size: " << queueSize << " packets\n";
    std::cout << "====================================================\n";
    
    // ========================================================================
    // SECTION 4: CREATE NETWORK TOPOLOGY - 3 nodes in a line
    // ========================================================================
    
    // Simple topology: [Source] --link1-- [Router] --link2-- [Destination]
    // This creates bottleneck at router where we test queue management
    
    NodeContainer nodes;
    nodes.Create(3);  // Create 3 nodes
    
    // ========================================================================
    // SECTION 5: CONFIGURE POINT-TO-POINT LINKS
    // ========================================================================
    
    // --- FAST LINK (Source to Router) ---
    // Fast link doesn't create congestion, so queue management isn't tested here
    PointToPointHelper p2pFast;
    p2pFast.SetDeviceAttribute("DataRate", StringValue("100Mbps"));  // Very fast
    p2pFast.SetChannelAttribute("Delay", StringValue("2ms"));        // Very low latency
    
    // --- BOTTLENECK LINK (Router to Destination) ---
    // This is where queue management happens - packets get queued and dropped here
    PointToPointHelper p2pBottleneck;
    p2pBottleneck.SetDeviceAttribute("DataRate", StringValue(std::to_string(bandwidth) + "Mbps"));
    p2pBottleneck.SetChannelAttribute("Delay", StringValue(std::to_string(latency) + "ms"));
    
    // ========================================================================
    // SECTION 6: INSTALL LINKS BETWEEN NODES
    // ========================================================================
    
    // Link 1: Source (node 0) to Router (node 1) - FAST, no congestion
    NetDeviceContainer devices1 = p2pFast.Install(nodes.Get(0), nodes.Get(1));
    
    // Link 2: Router (node 1) to Destination (node 2) - BOTTLENECK where queue fills up
    // This is where queue management (DropTail, RED, CoDel, PIE, etc.) is tested
    NetDeviceContainer devices2 = p2pBottleneck.Install(nodes.Get(1), nodes.Get(2));
    
    // Combine all devices for later reference
    NetDeviceContainer allDevices;
    allDevices.Add(devices1);
    allDevices.Add(devices2);
    
    // ========================================================================
    // SECTION 7: INSTALL INTERNET STACK (IP, TCP, UDP)
    // ========================================================================
    
    InternetStackHelper stack;
    stack.Install(nodes);  // Install on all nodes
    
    // ========================================================================
    // SECTION 8: SET UP QUEUE DISCIPLINE (DropTail = FIFO, no special logic)
    // ========================================================================
    
    TrafficControlHelper tch;
    
    // "PfifoFastQueueDisc" = simple FIFO queue (DropTail behavior)
    // When queue is full, new packets are dropped
    tch.SetRootQueueDisc("ns3::PfifoFastQueueDisc",
                        "MaxSize", StringValue(std::to_string(queueSize) + "p"));
    
    // Install this queue discipline on all devices
    tch.Install(allDevices);
    
    // ========================================================================
    // SECTION 9: ASSIGN IP ADDRESSES TO LINKS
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
    
    // Tell nodes how to route packets to each other
    Ipv4GlobalRoutingHelper::PopulateRoutingTables();
    
    // ========================================================================
    // SECTION 11: CREATE APPLICATIONS - Sender and Receiver
    // ========================================================================
    
    uint16_t port = 9;  // TCP port number
    
    // Get destination IP address (destination node is node 2, interface 1)
    Ipv4Address destAddress = interfaces2.GetAddress(1, 0);
    
    // --- CREATE SENDER (on Source node 0) ---
    // BulkSend = continuously sends TCP data
    BulkSendHelper sender("ns3::TcpSocketFactory",     // Use TCP protocol
                          InetSocketAddress(destAddress, port));
    sender.SetAttribute("MaxBytes", UintegerValue(0)); // 0 = send infinitely
    
    ApplicationContainer senderApp = sender.Install(nodes.Get(0));
    senderApp.Start(Seconds(0));   // Start at 0 seconds
    senderApp.Stop(Seconds(30));   // Stop at 30 seconds
    
    // --- CREATE RECEIVER (on Destination node 2) ---
    // PacketSink = receives TCP data
    PacketSinkHelper receiver("ns3::TcpSocketFactory",
                              InetSocketAddress(Ipv4Address::GetAny(), port));
    
    ApplicationContainer receiverApp = receiver.Install(nodes.Get(2));
    receiverApp.Start(Seconds(0));   // Start at 0 seconds
    receiverApp.Stop(Seconds(30));   // Stop at 30 seconds
    
    // ========================================================================
    // SECTION 12: INSTALL FLOW MONITOR - Measure performance
    // ========================================================================
    
    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();  // Monitor all links
    
    // ========================================================================
    // SECTION 13: RUN SIMULATION
    // ========================================================================
        
    Simulator::Stop(Seconds(30));  // Stop after 30 simulated seconds
    std::cout << "Running simulation for 30 seconds...\n";
    std::cout << "Algorithm: DropTail (FIFO queue)\n";
    Simulator::Run();
    
    // ========================================================================
    // SECTION 14: COLLECT STATISTICS
    // ========================================================================
    
    // Check for lost packets
    monitor->CheckForLostPackets();
    
    // Get flow classifier and statistics
    Ptr<Ipv4FlowClassifier> classifier = 
        DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());
    FlowMonitor::FlowStatsContainer stats = monitor->GetFlowStats();
    
    // ========================================================================
    // SECTION 15: CALCULATE AVERAGE METRICS
    // ========================================================================
    
    double totalDelay = 0;        // Sum of average delays (in ms)
    double totalThroughput = 0;   // Sum of throughputs (in Mbps)
    double totalLoss = 0;         // Sum of packet loss percentages
    int numFlows = 0;             // Number of flows
    
    // Loop through each flow and collect metrics
    for (auto& flow : stats)
    {
        // Delay = average time for packet to travel from source to destination
        if (flow.second.rxPackets > 0)
        {
            totalDelay += flow.second.delaySum.GetMilliSeconds() / 
                         (double)flow.second.rxPackets;
        }
        
        // Throughput = total data received / total time
        double flowTime = flow.second.timeLastRxPacket.GetSeconds() - 
                         flow.second.timeFirstTxPacket.GetSeconds();
        if (flowTime > 0)
        {
            totalThroughput += (flow.second.rxBytes * 8.0) / flowTime / 1e6;  // Convert to Mbps
        }
        
        // Loss = (packets sent - packets received) / packets sent * 100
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
    
    // ========================================================================
    // SECTION 17: PRINT RESULTS
    // ========================================================================
    
    std::cout << "\n====================================================\n";
    std::cout << "RESULTS:\n";
    std::cout << "  Average Delay: " << totalDelay << " ms\n";
    std::cout << "  Average Throughput: " << totalThroughput << " Mbps\n";
    std::cout << "  Average Packet Loss: " << totalLoss << "%\n";
    std::cout << "  Number of Flows: " << numFlows << "\n";
    std::cout << "====================================================\n";
    
    // ========================================================================
    // SECTION 18: WRITE RESULTS TO CSV FILE
    // ========================================================================
    
    std::ofstream out(outputFile, std::ios::app);  // Open in append mode
    
    // Write header if file is empty (first run)
    out << "Algorithm,Bandwidth(Mbps),Latency(ms),QueueSize(packets),"
        << "AvgDelay(ms),AvgThroughput(Mbps),AvgLoss(%)\n";
    
    // Write this run's data
    out << "DropTail," << bandwidth << "," << latency << "," << queueSize << ","
        << totalDelay << "," << totalThroughput << "," << totalLoss << "\n";
    
    out.close();
    std::cout << "Results written to: " << outputFile << "\n";
    
    // ========================================================================
    // SECTION 19: CLEANUP
    // ========================================================================
    
    Simulator::Destroy();  // Clean up all objects
    std::cout << "Simulation complete.\n";
    
    return 0;
}
