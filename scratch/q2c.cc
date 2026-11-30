// CSCE 3312 - Part (a): Static Routing and File Transfer

#include "ns3/applications-module.h"
#include "ns3/bridge-module.h"
#include "ns3/core-module.h"
#include "ns3/csma-module.h"
#include "ns3/flow-monitor-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"
#include "ns3/point-to-point-module.h"

using namespace ns3;
using namespace std;

// add a static route to a /24 LAN through a next hop router
void AddRoute(Ptr<Node> node, string network, string nextHop)
{
    Ptr<Ipv4> ipv4 = node->GetObject<Ipv4>();
    Ipv4StaticRoutingHelper helper;
    Ptr<Ipv4StaticRouting> routing = helper.GetStaticRouting(ipv4);

    // find which interface is on the same /30 as the next hop
    int iface = ipv4->GetInterfaceForPrefix(Ipv4Address(nextHop.c_str()),
                                            Ipv4Mask("255.255.255.252"));
    routing->AddNetworkRouteTo(Ipv4Address(network.c_str()),
                               Ipv4Mask("255.255.255.0"),
                               Ipv4Address(nextHop.c_str()),
                               iface);
}

int main(int argc, char* argv[])
{
    int maxMiB = 64;
    CommandLine cmd;
    cmd.AddValue("maxMiB", "File size to send (MiB)", maxMiB);
    cmd.Parse(argc, argv);

    // TCP segments carry 1448 bytes of data
    Config::SetDefault("ns3::TcpSocket::SegmentSize", UintegerValue(1448));

    // routers r[1] to r[6] (r[0] is not used)
    Ptr<Node> r[7];
    for (int i = 1; i <= 6; i++)
    {
        r[i] = CreateObject<Node>();
    }
    Ptr<Node> hostA = CreateObject<Node>();
    Ptr<Node> hostB = CreateObject<Node>();
    Ptr<Node> switchA = CreateObject<Node>();
    Ptr<Node> switchB = CreateObject<Node>();

    CsmaHelper csma;
    csma.SetChannelAttribute("DataRate", StringValue("80Mbps"));
    csma.SetChannelAttribute("Delay", StringValue("8us"));

    PointToPointHelper p2p;
    p2p.SetDeviceAttribute("DataRate", StringValue("30Mbps"));
    p2p.SetChannelAttribute("Delay", StringValue("4ms"));

    BridgeHelper bridge;

    // LAN A: R1 and Host A connected to Switch A
    NetDeviceContainer a1 = csma.Install(NodeContainer(r[1], switchA));
    NetDeviceContainer a2 = csma.Install(NodeContainer(hostA, switchA));
    NetDeviceContainer portsA;
    portsA.Add(a1.Get(1));
    portsA.Add(a2.Get(1));
    bridge.Install(switchA, portsA);

    // LAN B: R6 and Host B connected to Switch B
    NetDeviceContainer b1 = csma.Install(NodeContainer(r[6], switchB));
    NetDeviceContainer b2 = csma.Install(NodeContainer(hostB, switchB));
    NetDeviceContainer portsB;
    portsB.Add(b1.Get(1));
    portsB.Add(b2.Get(1));
    bridge.Install(switchB, portsB);

    // only static routing is installed
    Ipv4StaticRoutingHelper staticRouting;
    InternetStackHelper stack;
    stack.SetRoutingHelper(staticRouting);
    for (int i = 1; i <= 6; i++)
    {
        stack.Install(r[i]);
    }
    stack.Install(hostA);
    stack.Install(hostB);

    // LAN addresses (router = .1, host = .2)
    Ipv4AddressHelper address;
    address.SetBase("10.22.1.0", "255.255.255.0");
    address.Assign(a1.Get(0));
    address.Assign(a2.Get(0));
    address.SetBase("10.22.6.0", "255.255.255.0");
    address.Assign(b1.Get(0));
    address.Assign(b2.Get(0));

    // the 8 router links (the first router of each pair gets .1)
    int from[8] = {1, 1, 2, 2, 3, 4, 4, 5};
    int to[8] = {2, 3, 3, 4, 5, 5, 6, 6};
    string subnet[8] = {"10.22.12.0", "10.22.13.0", "10.22.23.0", "10.22.24.0",
                        "10.22.35.0", "10.22.45.0", "10.22.46.0", "10.22.56.0"};
    NetDeviceContainer links[8];
    for (int i = 0; i < 8; i++)
    {
        links[i] = p2p.Install(r[from[i]], r[to[i]]);
        address.SetBase(subnet[i].c_str(), "255.255.255.252");
        address.Assign(links[i]);
    }

    // default routes of the hosts (interface 1 is their LAN card)
    staticRouting.GetStaticRouting(hostA->GetObject<Ipv4>())
        ->SetDefaultRoute(Ipv4Address("10.22.1.1"), 1);
    staticRouting.GetStaticRouting(hostB->GetObject<Ipv4>())
        ->SetDefaultRoute(Ipv4Address("10.22.6.1"), 1);

    // routes to LAN B (10.22.6.0)
    AddRoute(r[1], "10.22.6.0", "10.22.13.2"); // R1 via R3
    AddRoute(r[2], "10.22.6.0", "10.22.24.2"); // R2 via R4
    AddRoute(r[3], "10.22.6.0", "10.22.35.2"); // R3 via R5
    AddRoute(r[4], "10.22.6.0", "10.22.46.2"); // R4 via R6
    AddRoute(r[5], "10.22.6.0", "10.22.56.2"); // R5 via R6

    // routes to LAN A (10.22.1.0)
    AddRoute(r[2], "10.22.1.0", "10.22.12.1"); // R2 via R1
    AddRoute(r[3], "10.22.1.0", "10.22.13.1"); // R3 via R1
    AddRoute(r[4], "10.22.1.0", "10.22.24.1"); // R4 via R2
    AddRoute(r[5], "10.22.1.0", "10.22.35.1"); // R5 via R3
    AddRoute(r[6], "10.22.1.0", "10.22.46.1"); // R6 via R4

    // save all routing tables to a file
    Ptr<OutputStreamWrapper> routesFile = Create<OutputStreamWrapper>("q2c-routes.txt", ios::out);
    Ipv4RoutingHelper::PrintRoutingTableAllAt(Seconds(0.5), routesFile);

    // receiver on Host B
    PacketSinkHelper sinkHelper("ns3::TcpSocketFactory",
                                InetSocketAddress(Ipv4Address::GetAny(), 5000));
    ApplicationContainer sinkApp = sinkHelper.Install(hostB);
    sinkApp.Start(Seconds(1.0));
    sinkApp.Stop(Seconds(45.0));

    // sender on Host A
    BulkSendHelper sender("ns3::TcpSocketFactory", InetSocketAddress(Ipv4Address("10.22.6.2"), 5000));
    sender.SetAttribute("MaxBytes", UintegerValue(maxMiB * 1024 * 1024));
    sender.SetAttribute("SendSize", UintegerValue(1448));
    ApplicationContainer sendApp = sender.Install(hostA);
    sendApp.Start(Seconds(1.2));
    sendApp.Stop(Seconds(45.0));

    FlowMonitorHelper flowHelper;
    Ptr<FlowMonitor> monitor = flowHelper.InstallAll();

    Simulator::Stop(Seconds(45.0));
    Simulator::Run();

    // ---------- results ----------
    Ptr<PacketSink> sink = DynamicCast<PacketSink>(sinkApp.Get(0));
    cout << "MaxBytes      = " << maxMiB * 1024 * 1024 << " bytes (" << maxMiB << " MiB)" << endl;
    cout << "BytesReceived = " << sink->GetTotalRx() << " bytes" << endl;

    cout << endl << "FlowMonitor summary" << endl;
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowHelper.GetClassifier());
    map<FlowId, FlowMonitor::FlowStats> stats = monitor->GetFlowStats();
    for (auto it = stats.begin(); it != stats.end(); it++)
    {
        Ipv4FlowClassifier::FiveTuple t = classifier->FindFlow(it->first);
        FlowMonitor::FlowStats s = it->second;

        double time = s.timeLastRxPacket.GetSeconds() - s.timeFirstTxPacket.GetSeconds();
        double throughput = s.rxBytes * 8.0 / time / 1000000.0;
        double delay = s.delaySum.GetSeconds() / s.rxPackets * 1000.0;
        double loss = 100.0 * s.lostPackets / s.txPackets;

        cout << "Flow " << t.sourceAddress << " -> " << t.destinationAddress << endl;
        cout << "  Tx packets = " << s.txPackets << ", Tx bytes = " << s.txBytes << endl;
        cout << "  Rx packets = " << s.rxPackets << ", Rx bytes = " << s.rxBytes << endl;
        cout << "  Lost packets = " << s.lostPackets << ", loss = " << loss << " %" << endl;
        cout << "  Last packet received at " << s.timeLastRxPacket.GetSeconds() << " s" << endl;
        cout << "  Average delay = " << delay << " ms" << endl;
        cout << "  Throughput = " << throughput << " Mbps" << endl;
    }

    // count the packets that entered each router link (shows the paths)
    cout << endl << "Packets sent on each router link" << endl;
    for (int i = 0; i < 8; i++)
    {
        Ptr<PointToPointNetDevice> d0 = DynamicCast<PointToPointNetDevice>(links[i].Get(0));
        Ptr<PointToPointNetDevice> d1 = DynamicCast<PointToPointNetDevice>(links[i].Get(1));
        cout << "  R" << from[i] << " -> R" << to[i] << " : "
             << d0->GetQueue()->GetTotalReceivedPackets() << endl;
        cout << "  R" << to[i] << " -> R" << from[i] << " : "
             << d1->GetQueue()->GetTotalReceivedPackets() << endl;
    }

    Simulator::Destroy();
    return 0;
}
