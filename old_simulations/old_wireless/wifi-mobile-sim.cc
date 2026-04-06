/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/mobility-module.h"
#include "ns3/wifi-module.h"
#include "ns3/applications-module.h"
#include "ns3/flow-monitor-module.h"
#include "ns3/energy-module.h"
#include "ns3/traffic-control-module.h"
#include "ns3/hybrid-aqm-v2-queue-disc.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("WifiMobileSim");

int main(int argc, char *argv[])
{
    uint32_t nNodes = 20;
    uint32_t nFlows = 10;
    uint32_t packetsPerSecond = 100;
    double nodeSpeed = 5.0;

    CommandLine cmd;
    cmd.AddValue("nNodes", "Number of nodes", nNodes);
    cmd.AddValue("nFlows", "Number of flows", nFlows);
    cmd.AddValue("packetsPerSecond", "Packets per second", packetsPerSecond);
    cmd.AddValue("nodeSpeed", "Node speed (m/s)", nodeSpeed);
    cmd.Parse(argc, argv);

    NodeContainer nodes;
    nodes.Create(nNodes);

    WifiHelper wifi;
    wifi.SetStandard(WIFI_STANDARD_80211g);
    YansWifiPhyHelper wifiPhy;
    YansWifiChannelHelper wifiChannel = YansWifiChannelHelper::Default();
    wifiPhy.SetChannel(wifiChannel.Create());
    
    WifiMacHelper wifiMac;
    wifiMac.SetType("ns3::AdhocWifiMac");
    NetDeviceContainer devices = wifi.Install(wifiPhy, wifiMac, nodes);

    MobilityHelper mobility;
    ObjectFactory pos;
    pos.SetTypeId("ns3::RandomRectanglePositionAllocator");
    pos.Set("X", StringValue("ns3::UniformRandomVariable[Min=0.0|Max=500.0]"));
    pos.Set("Y", StringValue("ns3::UniformRandomVariable[Min=0.0|Max=500.0]"));
    mobility.SetPositionAllocator(pos);
    
    std::string speedStr = "ns3::ConstantRandomVariable[Constant=" + std::to_string(nodeSpeed) + "]";
    mobility.SetMobilityModel("ns3::RandomWaypointMobilityModel",
                              "Speed", StringValue(speedStr),
                              "Pause", StringValue("ns3::ConstantRandomVariable[Constant=2.0]"),
                              "PositionAllocator", PointerValue(pos.Create()));
    mobility.Install(nodes);

    InternetStackHelper stack;
    stack.Install(nodes);

    TrafficControlHelper tch;
    tch.SetRootQueueDisc("ns3::HybridAqmV2QueueDisc");
    tch.Install(devices);

    Ipv4AddressHelper address;
    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces = address.Assign(devices);

    Ipv4GlobalRoutingHelper::PopulateRoutingTables();

    // Energy Model
    BasicEnergySourceHelper basicSourceHelper;
    basicSourceHelper.Set("BasicEnergySourceInitialEnergyJ", DoubleValue(10000.0));
    EnergySourceContainer sources = basicSourceHelper.Install(nodes);
    WifiRadioEnergyModelHelper radioEnergyHelper;
    DeviceEnergyModelContainer deviceModels = radioEnergyHelper.Install(devices, sources);

    // Apps (UDP OnOff)
    uint16_t port = 9;
    for (uint32_t i = 0; i < nFlows; ++i) {
        uint32_t srcId = i % nNodes;
        uint32_t dstId = (i + 1) % nNodes;
        
        OnOffHelper onoff("ns3::UdpSocketFactory", InetSocketAddress(interfaces.GetAddress(dstId), port));
        onoff.SetAttribute("OnTime", StringValue("ns3::ConstantRandomVariable[Constant=1]"));
        onoff.SetAttribute("OffTime", StringValue("ns3::ConstantRandomVariable[Constant=0]"));
        onoff.SetAttribute("DataRate", DataRateValue(DataRate(packetsPerSecond * 1024 * 8))); 
        
        ApplicationContainer apps = onoff.Install(nodes.Get(srcId));
        apps.Start(Seconds(1.0));
        apps.Stop(Seconds(10.0));
        
        PacketSinkHelper sink("ns3::UdpSocketFactory", InetSocketAddress(Ipv4Address::GetAny(), port));
        ApplicationContainer sinkApps = sink.Install(nodes.Get(dstId));
        sinkApps.Start(Seconds(0.0));
        sinkApps.Stop(Seconds(12.0));
    }

    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    Simulator::Stop(Seconds(13.0)); // 2s sink time + 1s extra pad
    Simulator::Run();

    // Stats
    monitor->CheckForLostPackets();
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());
    FlowMonitor::FlowStatsContainer stats = monitor->GetFlowStats();

    double totalThroughput = 0.0;
    double totalDelay = 0.0;
    uint32_t rxPackets = 0, txPackets = 0;

    for (auto const& iter : stats) {
        txPackets += iter.second.txPackets;
        rxPackets += iter.second.rxPackets;
        if (iter.second.rxPackets > 0) {
            totalThroughput += iter.second.rxBytes * 8.0 / (10.0 * 1000 * 1000); // Mbps
            totalDelay += iter.second.delaySum.GetMilliSeconds() / iter.second.rxPackets;
        }
    }

    double pdr = txPackets > 0 ? (double)rxPackets / txPackets * 100 : 0;
    double dropRatio = txPackets > 0 ? (double)(txPackets - rxPackets) / txPackets * 100 : 0;
    
    // Print CSV
    std::cout << nNodes << "," << nFlows << "," << packetsPerSecond << "," << nodeSpeed << "," 
              << totalThroughput << "," << (stats.size() > 0 ? totalDelay / stats.size() : 0) << "," 
              << pdr << "," << dropRatio << std::endl;

    Simulator::Destroy();
    return 0;
}
