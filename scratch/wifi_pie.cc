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

using namespace ns3;
NS_LOG_COMPONENT_DEFINE("WifiMobileSim_pie");

int
main(int argc, char* argv[])
{
    uint32_t nNodes = 20;
    uint32_t nFlows = 10;
    uint32_t packetsPerSecond = 120;
    uint32_t packetSize = 1024;
    uint32_t queueSizePackets = 60;
    uint32_t hotspotNode = 0;
    uint32_t bottleneckReceiver = 1;
    bool singleBottleneck = true;
    double nodeSpeed = 5.0;
    double pauseTime = 0.0;
    double areaSize = 150.0;
    double maxRangeFactor = 1.5;
    double appStartTime = 5.0;
    double appStopTime = 15.0;
    double simStopTime = 20.0;

    const uint16_t basePort = 9000;

    CommandLine cmd;
    cmd.AddValue("nNodes", "Number of nodes", nNodes);
    cmd.AddValue("nFlows", "Number of flows", nFlows);
    cmd.AddValue("packetsPerSecond", "Packets per second per flow", packetsPerSecond);
    cmd.AddValue("packetSize", "Packet size in bytes", packetSize);
    cmd.AddValue("queueSizePackets", "Queue limit in packets for queue disc", queueSizePackets);
    cmd.AddValue("singleBottleneck", "If true, all flows originate from hotspotNode", singleBottleneck);
    cmd.AddValue("hotspotNode", "Node id to use as common sender when singleBottleneck=true", hotspotNode);
    cmd.AddValue("bottleneckReceiver",
                 "Node id to use as common receiver when singleBottleneck=true",
                 bottleneckReceiver);
    cmd.AddValue("nodeSpeed", "Node speed (m/s)", nodeSpeed);
    cmd.AddValue("pauseTime", "Pause time for random waypoint (s)", pauseTime);
    cmd.AddValue("areaSize", "Square area side length for node placement (m)", areaSize);
    cmd.AddValue("maxRangeFactor", "Radio max range multiplier over areaSize", maxRangeFactor);
    cmd.AddValue("appStartTime", "Application start time (s)", appStartTime);
    cmd.AddValue("appStopTime", "Application stop time (s)", appStopTime);
    cmd.AddValue("simStopTime", "Simulation stop time (s)", simStopTime);
    cmd.Parse(argc, argv);

    if (nNodes < 2 || nFlows == 0 || packetSize == 0 || queueSizePackets == 0 || hotspotNode >= nNodes ||
        bottleneckReceiver >= nNodes ||
        nFlows > static_cast<uint32_t>(65535 - basePort) || appStopTime <= appStartTime || simStopTime <= appStopTime)
    {
        NS_LOG_UNCOND("Invalid parameters.");
        NS_LOG_UNCOND("Require nNodes>=2, nFlows>0, packetSize>0, queueSizePackets>0,");
        NS_LOG_UNCOND("hotspotNode<nNodes, bottleneckReceiver<nNodes,");
        NS_LOG_UNCOND("nFlows<=(65535-basePort), appStartTime<appStopTime<simStopTime.");
        return 1;
    }

    NodeContainer nodes;
    nodes.Create(nNodes);

    WifiHelper wifi;
    wifi.SetStandard(WIFI_STANDARD_80211g);
    wifi.SetRemoteStationManager("ns3::ConstantRateWifiManager",
                                 "DataMode",
                                 StringValue("ErpOfdmRate6Mbps"),
                                 "ControlMode",
                                 StringValue("ErpOfdmRate6Mbps"));

    YansWifiPhyHelper wifiPhy;
    YansWifiChannelHelper wifiChannel = YansWifiChannelHelper::Default();
    double maxRange = areaSize * maxRangeFactor;
    if (maxRange < 1.0)
    {
        maxRange = 1.0;
    }
    wifiChannel.AddPropagationLoss("ns3::RangePropagationLossModel", "MaxRange", DoubleValue(maxRange));
    wifiPhy.SetChannel(wifiChannel.Create());
    wifiPhy.Set("TxPowerStart", DoubleValue(18.0));
    wifiPhy.Set("TxPowerEnd", DoubleValue(18.0));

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

    if (nodeSpeed <= 0.0)
    {
        mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    }
    else
    {
        std::string speedStr = "ns3::ConstantRandomVariable[Constant=" + std::to_string(nodeSpeed) + "]";
        std::string pauseStr = "ns3::ConstantRandomVariable[Constant=" + std::to_string(pauseTime) + "]";
        mobility.SetMobilityModel("ns3::RandomWaypointMobilityModel",
                                  "Speed",
                                  StringValue(speedStr),
                                  "Pause",
                                  StringValue(pauseStr),
                                  "PositionAllocator",
                                  PointerValue(positionAllocator));
    }
    mobility.Install(nodes);

    AodvHelper aodv;
    InternetStackHelper stack;
    stack.SetRoutingHelper(aodv);
    stack.Install(nodes);

    TrafficControlHelper tch;
    tch.SetRootQueueDisc("ns3::PieQueueDisc",
                         "QueueDelayReference",
                         TimeValue(MilliSeconds(5)),
                         "Tupdate",
                         TimeValue(MilliSeconds(16)),
                         "A",
                         DoubleValue(0.25),
                         "B",
                         DoubleValue(2.5));
    NetDeviceContainer queueDevices;
    if (singleBottleneck)
    {
        queueDevices.Add(devices.Get(hotspotNode));
    }
    else
    {
        queueDevices = devices;
    }
    QueueDiscContainer qdiscs = tch.Install(queueDevices);
    NS_ABORT_MSG_IF(qdiscs.GetN() != queueDevices.GetN(), "Queue disc installation failed on one or more devices");

    QueueSize maxQueueSize(std::to_string(queueSizePackets) + "p");
    for (uint32_t i = 0; i < qdiscs.GetN(); ++i)
    {
        qdiscs.Get(i)->SetMaxSize(maxQueueSize);
    }

    Ipv4AddressHelper address;
    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces = address.Assign(devices);

    BasicEnergySourceHelper basicSourceHelper;
    basicSourceHelper.Set("BasicEnergySourceInitialEnergyJ", DoubleValue(10000.0));
    energy::EnergySourceContainer sources = basicSourceHelper.Install(nodes);
    WifiRadioEnergyModelHelper radioEnergyHelper;
    radioEnergyHelper.Install(devices, sources);

    for (uint32_t i = 0; i < nFlows; ++i)
    {
        uint32_t srcId = i % nNodes;
        uint32_t dstId = (i + 1) % nNodes;

        if (singleBottleneck)
        {
            srcId = hotspotNode;
            dstId = bottleneckReceiver;
            if (dstId == srcId)
            {
                dstId = (dstId + 1) % nNodes;
            }
        }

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
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());
    NS_ABORT_MSG_IF(classifier == nullptr, "Failed to get Ipv4FlowClassifier");

    uint64_t totalRxBytes = 0;
    double totalDelayMs = 0.0;
    uint64_t totalDelaySamples = 0;
    uint64_t rxPackets = 0;
    uint64_t txPackets = 0;
    double appDuration = appStopTime - appStartTime;

    for (auto const& iter : stats)
    {
        Ipv4FlowClassifier::FiveTuple tuple = classifier->FindFlow(iter.first);

        if (tuple.protocol != 17 || tuple.destinationPort < basePort || tuple.destinationPort >= basePort + nFlows)
        {
            continue;
        }

        txPackets += iter.second.txPackets;
        rxPackets += iter.second.rxPackets;
        totalRxBytes += iter.second.rxBytes;

        if (iter.second.rxPackets > 0)
        {
            totalDelayMs += iter.second.delaySum.GetSeconds() * 1000.0;
            totalDelaySamples += iter.second.rxPackets;
        }
    }

    double totalThroughputMbps = appDuration > 0.0 ? totalRxBytes * 8.0 / (appDuration * 1000.0 * 1000.0) : 0.0;
    double avgDelayMs = totalDelaySamples > 0 ? totalDelayMs / static_cast<double>(totalDelaySamples) : 0.0;
    double pdr = txPackets > 0 ? static_cast<double>(rxPackets) * 100.0 / static_cast<double>(txPackets) : 0.0;
    double dropRatio = txPackets > 0 ? static_cast<double>(txPackets - rxPackets) * 100.0 / static_cast<double>(txPackets) : 0.0;

    std::cout << "pie," << nNodes << "," << nFlows << "," << packetsPerSecond << "," << nodeSpeed << "," << totalThroughputMbps
              << "," << avgDelayMs << "," << pdr << "," << dropRatio << std::endl;

    Simulator::Destroy();
    return 0;
}
