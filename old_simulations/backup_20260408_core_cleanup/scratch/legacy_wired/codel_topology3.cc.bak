/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/*
 * CoDel (Controlled Delay) Queue Management Simulator - Topology 3: Multi-Source Aggregation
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

NS_LOG_COMPONENT_DEFINE("CoDelTopology3");

// Topology 3: Three competing flows
// Source1 ─┐
// Source2 ─┼--[AggRouter]--[CoreRouter CoDel]-- Destination
// Source3 ─┘

int main(int argc, char* argv[])
{
    uint64_t bottleneckBandwidth = 10;
    uint32_t latency = 10;
    std::string outputFile = "codel_topology3_results.csv";
    uint32_t queueSize = 100;
    double simulationTime = 30.0;
    uint64_t incomingPressureRatio = 30;
    uint64_t aggregatePressureRatio = 5;
    double accessDelayMs = 2.0;
    double mediumDelayMs = 5.0;
    double flow2StartTime = 0.0;
    double flow3StartTime = 0.0;
    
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
    
    uint64_t incomingBandwidth = bottleneckBandwidth * incomingPressureRatio;
    uint64_t aggregateBandwidth = bottleneckBandwidth * aggregatePressureRatio;
    
    std::cout << "====================================================\n";
    std::cout << "CoDel - TOPOLOGY 3: Multi-Source Aggregation\n";
    std::cout << "Algorithm: CoDel (Controlled Delay)\n";
    std::cout << "====================================================\n";
    
    NodeContainer nodes;
    nodes.Create(6);
    
    PointToPointHelper p2pFast, p2pMedium, p2pBottleneck;
    p2pFast.SetDeviceAttribute("DataRate", StringValue(std::to_string(incomingBandwidth) + "Mbps"));
    p2pFast.SetChannelAttribute("Delay", StringValue(std::to_string(accessDelayMs) + "ms"));
    
    p2pMedium.SetDeviceAttribute("DataRate", StringValue(std::to_string(aggregateBandwidth) + "Mbps"));
    p2pMedium.SetChannelAttribute("Delay", StringValue(std::to_string(mediumDelayMs) + "ms"));
    
    p2pBottleneck.SetDeviceAttribute("DataRate", StringValue(std::to_string(bottleneckBandwidth) + "Mbps"));
    p2pBottleneck.SetChannelAttribute("Delay", StringValue(std::to_string(latency) + "ms"));
    p2pBottleneck.SetQueue("ns3::DropTailQueue", "MaxSize", StringValue("1p"));
    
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
    
    InternetStackHelper stack;
    stack.Install(nodes);
    
    TrafficControlHelper tch;
    tch.SetRootQueueDisc("ns3::CoDelQueueDisc",
                        "MaxSize", StringValue(std::to_string(queueSize) + "p"),
                        "Target", StringValue("5ms"),
                        "Interval", StringValue("100ms"));
    
    // Install ONLY on core router's bottleneck outgoing interface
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
    
    BulkSendHelper sender1("ns3::TcpSocketFactory", InetSocketAddress(destAddress, port1));
    sender1.SetAttribute("MaxBytes", UintegerValue(0));
    ApplicationContainer senderApp1 = sender1.Install(nodes.Get(0));
    senderApp1.Start(Seconds(0));
    senderApp1.Stop(Seconds(simulationTime));
    
    BulkSendHelper sender2("ns3::TcpSocketFactory", InetSocketAddress(destAddress, port2));
    sender2.SetAttribute("MaxBytes", UintegerValue(0));
    ApplicationContainer senderApp2 = sender2.Install(nodes.Get(1));
    senderApp2.Start(Seconds(flow2StartTime));
    senderApp2.Stop(Seconds(simulationTime));
    
    BulkSendHelper sender3("ns3::TcpSocketFactory", InetSocketAddress(destAddress, port3));
    sender3.SetAttribute("MaxBytes", UintegerValue(0));
    ApplicationContainer senderApp3 = sender3.Install(nodes.Get(2));
    senderApp3.Start(Seconds(flow3StartTime));
    senderApp3.Stop(Seconds(simulationTime));
    
    PacketSinkHelper receiver1("ns3::TcpSocketFactory", InetSocketAddress(Ipv4Address::GetAny(), port1));
    ApplicationContainer receiverApp1 = receiver1.Install(nodes.Get(5));
    receiverApp1.Start(Seconds(0));
    receiverApp1.Stop(Seconds(simulationTime));
    
    PacketSinkHelper receiver2("ns3::TcpSocketFactory", InetSocketAddress(Ipv4Address::GetAny(), port2));
    ApplicationContainer receiverApp2 = receiver2.Install(nodes.Get(5));
    receiverApp2.Start(Seconds(0));
    receiverApp2.Stop(Seconds(simulationTime));
    
    PacketSinkHelper receiver3("ns3::TcpSocketFactory", InetSocketAddress(Ipv4Address::GetAny(), port3));
    ApplicationContainer receiverApp3 = receiver3.Install(nodes.Get(5));
    receiverApp3.Start(Seconds(0));
    receiverApp3.Stop(Seconds(simulationTime));
    
    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();
    
    Simulator::Stop(Seconds(simulationTime));
    Simulator::Run();
    
    monitor->CheckForLostPackets();
    FlowMonitor::FlowStatsContainer stats = monitor->GetFlowStats();
    
    double totalDelay = 0, totalThroughput = 0, totalLoss = 0;
    int numFlows = 0;
    double flow1Throughput = 0, flow2Throughput = 0, flow3Throughput = 0;
    
    for (auto& flow : stats)
    {
        if (flow.second.rxPackets > 0)
            totalDelay += flow.second.delaySum.GetMilliSeconds() / (double)flow.second.rxPackets;
        
        double flowTime = flow.second.timeLastRxPacket.GetSeconds() - flow.second.timeFirstTxPacket.GetSeconds();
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
            totalLoss += (flow.second.txPackets - flow.second.rxPackets) * 100.0 / flow.second.txPackets;
        
        numFlows++;
    }
    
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
        double sumSquared = flow1Throughput * flow1Throughput + flow2Throughput * flow2Throughput + flow3Throughput * flow3Throughput;
        if (sumSquared > 0)
            fairnessIndex = (sumThroughput * sumThroughput) / (numFlows * sumSquared);
    }
    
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
    out << "CoDel,3," << bottleneckBandwidth << "," << latency << "," << queueSize << "," << incomingPressureRatio << "," << aggregatePressureRatio << ","
        << totalDelay << "," << totalThroughput << "," << totalLoss << ","
        << fairnessIndex << "\n";
    out.close();
    
    Simulator::Destroy();
    return 0;
}
