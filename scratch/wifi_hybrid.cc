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
#include "ns3/aodv-module.h"
#include "ns3/hybrid-aqm-v2-queue-disc.h" 

using namespace ns3;
NS_LOG_COMPONENT_DEFINE("WifiMobileSim_hybrid");

int
main(int argc, char* argv[])
{
    uint32_t nNodes = 20;
    uint32_t nFlows = 10;
    uint32_t packetsPerSecond = 1000;
    uint32_t packetSize = 1024;
    double nodeSpeed = 0.0;
    double pauseTime = 0.0;
    double areaSize = 150.0;
    double appStartTime = 5.0;
    double appStopTime = 15.0;
    double simStopTime = 20.0;

    CommandLine cmd;
    cmd.AddValue("nNodes", "Number of nodes", nNodes);
    cmd.AddValue("nFlows", "Number of flows", nFlows);
    cmd.AddValue("packetsPerSecond", "Packets per second per flow", packetsPerSecond);
    cmd.AddValue("packetSize", "Packet size in bytes", packetSize);
    cmd.AddValue("nodeSpeed", "Node speed (m/s)", nodeSpeed);
    cmd.AddValue("pauseTime", "Pause time for random waypoint (s)", pauseTime);
    cmd.AddValue("areaSize", "Square area side length for node placement (m)", areaSize);
    cmd.AddValue("appStartTime", "Application start time (s)", appStartTime);
    cmd.AddValue("appStopTime", "Application stop time (s)", appStopTime);
    cmd.AddValue("simStopTime", "Simulation stop time (s)", simStopTime);
    cmd.Parse(argc, argv);

    if (nNodes < 2 || nFlows == 0 || packetSize == 0 || appStopTime <= appStartTime || simStopTime <= appStopTime)
    {
        NS_LOG_UNCOND("Invalid parameters. Require nNodes>=2, nFlows>0, packetSize>0, appStartTime<appStopTime<simStopTime.");
        return 1;
    }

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
    std::string areaMax = std::to_string(areaSize);
    pos.Set("X", StringValue("ns3::UniformRandomVariable[Min=0.0|Max=" + areaMax + "]"));
    pos.Set("Y", StringValue("ns3::UniformRandomVariable[Min=0.0|Max=" + areaMax + "]"));
    Ptr<PositionAllocator> positionAllocator = pos.Create()->GetObject<PositionAllocator>();
    mobility.SetPositionAllocator(positionAllocator);

    std::string speedStr = "ns3::ConstantRandomVariable[Constant=" + std::to_string(nodeSpeed) + "]";
    std::string pauseStr = "ns3::ConstantRandomVariable[Constant=" + std::to_string(pauseTime) + "]";
    mobility.SetMobilityModel("ns3::RandomWaypointMobilityModel",
                              "Speed",
                              StringValue(speedStr),
                              "Pause",
                              StringValue(pauseStr),
                              "PositionAllocator",
                              PointerValue(positionAllocator));
    mobility.Install(nodes);

    AodvHelper aodv;
    InternetStackHelper stack;
    stack.SetRoutingHelper(aodv);
    stack.Install(nodes);

    TrafficControlHelper tch;
    tch.SetRootQueueDisc("ns3::HybridAqmV2QueueDisc");
    QueueDiscContainer qdiscs = tch.Install(devices);
    NS_ABORT_MSG_IF(qdiscs.GetN() != devices.GetN(), "Queue disc installation failed on one or more devices");

    Ipv4AddressHelper address;
    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces = address.Assign(devices);

    BasicEnergySourceHelper basicSourceHelper;
    basicSourceHelper.Set("BasicEnergySourceInitialEnergyJ", DoubleValue(10000.0));
    energy::EnergySourceContainer sources = basicSourceHelper.Install(nodes);
    WifiRadioEnergyModelHelper radioEnergyHelper;
    radioEnergyHelper.Install(devices, sources);

    const uint16_t basePort = 9000;
    for (uint32_t i = 0; i < nFlows; ++i)
    {
        uint32_t srcId = i % nNodes;
        uint32_t dstId = (i + 1) % nNodes;
        uint16_t flowPort = static_cast<uint16_t>(basePort + i);

        OnOffHelper onoff("ns3::UdpSocketFactory", InetSocketAddress(interfaces.GetAddress(dstId), flowPort));
        onoff.SetAttribute("OnTime", StringValue("ns3::ConstantRandomVariable[Constant=1]"));
        onoff.SetAttribute("OffTime", StringValue("ns3::ConstantRandomVariable[Constant=0]"));
        onoff.SetAttribute("PacketSize", UintegerValue(packetSize));
        uint64_t flowDataRate = static_cast<uint64_t>(packetsPerSecond) * packetSize * 8;
        onoff.SetAttribute("DataRate", DataRateValue(DataRate(flowDataRate)));

        ApplicationContainer apps = onoff.Install(nodes.Get(srcId));
        apps.Start(Seconds(appStartTime));
        apps.Stop(Seconds(appStopTime));

        PacketSinkHelper sink("ns3::UdpSocketFactory", InetSocketAddress(Ipv4Address::GetAny(), flowPort));
        ApplicationContainer sinkApps = sink.Install(nodes.Get(dstId));
        sinkApps.Start(Seconds(0.0));
        sinkApps.Stop(Seconds(simStopTime));
    }

    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    Simulator::Stop(Seconds(simStopTime));
    Simulator::Run();

    monitor->CheckForLostPackets();
    FlowMonitor::FlowStatsContainer stats = monitor->GetFlowStats();

    double totalThroughputMbps = 0.0;
    double totalDelayMs = 0.0;
    uint64_t totalDelaySamples = 0;
    uint32_t rxPackets = 0;
    uint32_t txPackets = 0;
    double appDuration = appStopTime - appStartTime;

    for (auto const& iter : stats)
    {
        txPackets += iter.second.txPackets;
        rxPackets += iter.second.rxPackets;
        if (iter.second.rxPackets > 0)
        {
            totalThroughputMbps += iter.second.rxBytes * 8.0 / (appDuration * 1000.0 * 1000.0);
            totalDelayMs += iter.second.delaySum.GetSeconds() * 1000.0;
            totalDelaySamples += iter.second.rxPackets;
        }
    }

    double avgDelayMs = totalDelaySamples > 0 ? totalDelayMs / static_cast<double>(totalDelaySamples) : 0.0;
    double pdr = txPackets > 0 ? static_cast<double>(rxPackets) * 100.0 / static_cast<double>(txPackets) : 0.0;
    double dropRatio = txPackets > 0 ? static_cast<double>(txPackets - rxPackets) * 100.0 / static_cast<double>(txPackets) : 0.0;

    std::cout << "hybrid," << nNodes << "," << nFlows << "," << packetsPerSecond << "," << nodeSpeed << "," << totalThroughputMbps
              << "," << avgDelayMs << "," << pdr << "," << dropRatio << std::endl;

    Simulator::Destroy();
    return 0;
}
