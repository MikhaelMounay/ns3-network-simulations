// CSCE 3312 - Part (c): OSPF-like Dynamic Routing with Link Failure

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

Ptr<PacketSink> sink;  // receiver app on Host B
uint64_t lastRx = 0;   // bytes received at the previous check

// print the received bytes every 2 seconds
void PrintProgress()
{
    uint64_t rx = sink->GetTotalRx();
    double rate = (rx - lastRx) * 8.0 / 2.0 / 1000000.0;
    cout << "t = " << Simulator::Now().GetSeconds() << " s  BytesReceived = " << rx << "  ("
         << rate << " Mbps)" << endl;
    lastRx = rx;
    Simulator::Schedule(Seconds(2.0), &PrintProgress);
}

// R3-R5 goes down: turn off both interfaces and recompute the routes
void LinkDown(Ptr<Node> r3, int ifR3, Ptr<Node> r5, int ifR5)
{
    r3->GetObject<Ipv4>()->SetDown(ifR3);
    r5->GetObject<Ipv4>()->SetDown(ifR5);
    Ipv4GlobalRoutingHelper::RecomputeRoutingTables();
    cout << "t = " << Simulator::Now().GetSeconds() << " s  *** LINK R3-R5 FAILED ***" << endl;
}

// R3-R5 comes back: turn the interfaces on and recompute again
void LinkUp(Ptr<Node> r3, int ifR3, Ptr<Node> r5, int ifR5)
{
    r3->GetObject<Ipv4>()->SetUp(ifR3);
    r5->GetObject<Ipv4>()->SetUp(ifR5);
    Ipv4GlobalRoutingHelper::RecomputeRoutingTables();
    cout << "t = " << Simulator::Now().GetSeconds() << " s  *** LINK R3-R5 RESTORED ***" << endl;
}

int main(int argc, char* argv[])
{
    int fastMetric = 2;
    double stopTime = 115.0;
    CommandLine cmd;
    cmd.AddValue("fastMetric", "Metric of each fast path link", fastMetric);
    cmd.AddValue("stopTime", "Simulation stop time (s)", stopTime);
    cmd.Parse(argc, argv);

    Config::SetDefault("ns3::TcpSocket::SegmentSize", UintegerValue(1448));

    // routers r[1] to r[7]
    Ptr<Node> r[8];
    for (int i = 1; i <= 7; i++)
    {
        r[i] = CreateObject<Node>();
    }
    Ptr<Node> hostA = CreateObject<Node>();
    Ptr<Node> hostB = CreateObject<Node>();
    Ptr<Node> switchA = CreateObject<Node>();
    Ptr<Node> switchB = CreateObject<Node>();

    CsmaHelper csma;
    csma.SetChannelAttribute("DataRate", StringValue("100Mbps"));

    BridgeHelper bridge;

    // LAN A: R1 and Host A on Switch A
    NetDeviceContainer a1 = csma.Install(NodeContainer(r[1], switchA));
    NetDeviceContainer a2 = csma.Install(NodeContainer(hostA, switchA));
    NetDeviceContainer portsA;
    portsA.Add(a1.Get(1));
    portsA.Add(a2.Get(1));
    bridge.Install(switchA, portsA);

    // LAN B: R7 and Host B on Switch B
    NetDeviceContainer b1 = csma.Install(NodeContainer(r[7], switchB));
    NetDeviceContainer b2 = csma.Install(NodeContainer(hostB, switchB));
    NetDeviceContainer portsB;
    portsB.Add(b1.Get(1));
    portsB.Add(b2.Get(1));
    bridge.Install(switchB, portsB);

    // routers: default ns-3 stack (static + global routing)
    InternetStackHelper routerStack;
    for (int i = 1; i <= 7; i++)
    {
        routerStack.Install(r[i]);
    }

    // hosts: static routing only
    Ipv4StaticRoutingHelper staticRouting;
    InternetStackHelper hostStack;
    hostStack.SetRoutingHelper(staticRouting);
    hostStack.Install(hostA);
    hostStack.Install(hostB);

    // LAN addresses (router = .1, host = .2)
    Ipv4AddressHelper address;
    address.SetBase("10.54.1.0", "255.255.255.0");
    address.Assign(a1.Get(0));
    address.Assign(a2.Get(0));
    address.SetBase("10.54.7.0", "255.255.255.0");
    address.Assign(b1.Get(0));
    address.Assign(b2.Get(0));

    // router links: the first 3 are the slow path, the last 4 the fast path
    int from[7] = {1, 2, 4, 1, 3, 5, 6};
    int to[7] = {2, 4, 7, 3, 5, 6, 7};
    string subnet[7] = {"10.54.12.0", "10.54.24.0", "10.54.47.0", "10.54.13.0",
                        "10.54.35.0", "10.54.56.0", "10.54.67.0"};
    NetDeviceContainer links[7];

    PointToPointHelper p2p;
    p2p.SetChannelAttribute("Delay", StringValue("5ms"));

    for (int i = 0; i < 7; i++)
    {
        int metric;
        if (i < 3)
        {
            p2p.SetDeviceAttribute("DataRate", StringValue("20Mbps"));
            metric = 9;
        }
        else
        {
            p2p.SetDeviceAttribute("DataRate", StringValue("60Mbps"));
            metric = fastMetric;
        }
        links[i] = p2p.Install(r[from[i]], r[to[i]]);
        address.SetBase(subnet[i].c_str(), "255.255.255.252");
        Ipv4InterfaceContainer ifaces = address.Assign(links[i]);

        // same metric on both ends of the link
        r[from[i]]->GetObject<Ipv4>()->SetMetric(ifaces.Get(0).second, metric);
        r[to[i]]->GetObject<Ipv4>()->SetMetric(ifaces.Get(1).second, metric);
    }

    // default routes of the hosts
    staticRouting.GetStaticRouting(hostA->GetObject<Ipv4>())
        ->SetDefaultRoute(Ipv4Address("10.54.1.1"), 1);
    staticRouting.GetStaticRouting(hostB->GetObject<Ipv4>())
        ->SetDefaultRoute(Ipv4Address("10.54.7.1"), 1);

    // build the shortest path routes on all routers
    Ipv4GlobalRoutingHelper::PopulateRoutingTables();

    cout << "Slow path cost = 3 x 9 = 27" << endl;
    cout << "Fast path cost = 4 x " << fastMetric << " = " << 4 * fastMetric << endl;

    // failure and restore of R3-R5
    int ifR3 = r[3]->GetObject<Ipv4>()->GetInterfaceForAddress(Ipv4Address("10.54.35.1"));
    int ifR5 = r[5]->GetObject<Ipv4>()->GetInterfaceForAddress(Ipv4Address("10.54.35.2"));
    Simulator::Schedule(Seconds(18.0), &LinkDown, r[3], ifR3, r[5], ifR5);
    Simulator::Schedule(Seconds(43.0), &LinkUp, r[3], ifR3, r[5], ifR5);

    // routing tables of the routers at 14, 25 and 55 s
    Ptr<OutputStreamWrapper> routesFile = Create<OutputStreamWrapper>("ospf-routes.txt", ios::out);
    double times[3] = {14.0, 25.0, 55.0};
    for (int t = 0; t < 3; t++)
    {
        for (int i = 1; i <= 7; i++)
        {
            Ipv4RoutingHelper::PrintRoutingTableAt(Seconds(times[t]), r[i], routesFile);
        }
    }

    // receiver on Host B
    PacketSinkHelper sinkHelper("ns3::TcpSocketFactory",
                                InetSocketAddress(Ipv4Address::GetAny(), 5000));
    ApplicationContainer sinkApp = sinkHelper.Install(hostB);
    sinkApp.Start(Seconds(1.0));
    sinkApp.Stop(Seconds(stopTime));
    sink = DynamicCast<PacketSink>(sinkApp.Get(0));

    // sender on Host A
    BulkSendHelper sender("ns3::TcpSocketFactory", InetSocketAddress(Ipv4Address("10.54.7.2"), 5000));
    sender.SetAttribute("MaxBytes", UintegerValue(300 * 1024 * 1024));
    sender.SetAttribute("SendSize", UintegerValue(1448));
    ApplicationContainer sendApp = sender.Install(hostA);
    sendApp.Start(Seconds(1.2));
    sendApp.Stop(Seconds(stopTime));

    Simulator::Schedule(Seconds(2.0), &PrintProgress);

    FlowMonitorHelper flowHelper;
    Ptr<FlowMonitor> monitor = flowHelper.InstallAll();

    Simulator::Stop(Seconds(stopTime));
    Simulator::Run();

    // ---------- results ----------
    cout << endl;
    cout << "MaxBytes      = " << 300 * 1024 * 1024 << " bytes (300 MiB)" << endl;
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

    // packets that entered each router link (shows which path was used)
    cout << endl << "Packets sent on each router link" << endl;
    for (int i = 0; i < 7; i++)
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
