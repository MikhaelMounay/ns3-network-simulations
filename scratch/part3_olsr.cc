// CSCE 3312 - Part (b): OLSR Dynamic Routing with Two Link Failures

#include "ns3/applications-module.h"
#include "ns3/bridge-module.h"
#include "ns3/core-module.h"
#include "ns3/csma-module.h"
#include "ns3/flow-monitor-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"
#include "ns3/olsr-module.h"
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
         << rate << " Mbps)";
    if (rx == lastRx && rx > 0)
    {
        cout << "  <-- no progress";
    }
    cout << endl;
    lastRx = rx;
    Simulator::Schedule(Seconds(2.0), &PrintProgress);
}

// a link fails: both ends drop every packet they receive
void LinkDown(NetDeviceContainer link, string name)
{
    Ptr<RateErrorModel> em = CreateObject<RateErrorModel>();
    em->SetUnit(RateErrorModel::ERROR_UNIT_PACKET);
    em->SetRate(1.0);
    link.Get(0)->SetAttribute("ReceiveErrorModel", PointerValue(em));
    link.Get(1)->SetAttribute("ReceiveErrorModel", PointerValue(em));
    cout << "t = " << Simulator::Now().GetSeconds() << " s  *** LINK " << name << " FAILED ***"
         << endl;
}

// the link comes back: drop nothing
void LinkUp(NetDeviceContainer link, string name)
{
    Ptr<RateErrorModel> em = CreateObject<RateErrorModel>();
    em->SetUnit(RateErrorModel::ERROR_UNIT_PACKET);
    em->SetRate(0.0);
    link.Get(0)->SetAttribute("ReceiveErrorModel", PointerValue(em));
    link.Get(1)->SetAttribute("ReceiveErrorModel", PointerValue(em));
    cout << "t = " << Simulator::Now().GetSeconds() << " s  *** LINK " << name << " RESTORED ***"
         << endl;
}

int main(int argc, char* argv[])
{
    double firstFail = 20.0;
    CommandLine cmd;
    cmd.AddValue("firstFail", "Time when link R2-R4 fails (s)", firstFail);
    cmd.Parse(argc, argv);

    Config::SetDefault("ns3::TcpSocket::SegmentSize", UintegerValue(1448));

    // routers r[1] to r[5]
    Ptr<Node> r[6];
    for (int i = 1; i <= 5; i++)
    {
        r[i] = CreateObject<Node>();
    }
    Ptr<Node> hostA = CreateObject<Node>();
    Ptr<Node> hostB = CreateObject<Node>();
    Ptr<Node> switchA = CreateObject<Node>();
    Ptr<Node> switchB = CreateObject<Node>();

    CsmaHelper csma;
    csma.SetChannelAttribute("DataRate", StringValue("100Mbps"));
    csma.SetChannelAttribute("Delay", StringValue("8us"));

    PointToPointHelper p2p;
    p2p.SetDeviceAttribute("DataRate", StringValue("20Mbps"));
    p2p.SetChannelAttribute("Delay", StringValue("5ms"));

    BridgeHelper bridge;

    // LAN A: R1 and Host A on Switch A
    NetDeviceContainer a1 = csma.Install(NodeContainer(r[1], switchA));
    NetDeviceContainer a2 = csma.Install(NodeContainer(hostA, switchA));
    NetDeviceContainer portsA;
    portsA.Add(a1.Get(1));
    portsA.Add(a2.Get(1));
    bridge.Install(switchA, portsA);

    // LAN B: R4 and Host B on Switch B
    NetDeviceContainer b1 = csma.Install(NodeContainer(r[4], switchB));
    NetDeviceContainer b2 = csma.Install(NodeContainer(hostB, switchB));
    NetDeviceContainer portsB;
    portsB.Add(b1.Get(1));
    portsB.Add(b2.Get(1));
    bridge.Install(switchB, portsB);

    // routers run OLSR (static routing is kept for the directly connected networks)
    OlsrHelper olsr;
    Ipv4StaticRoutingHelper staticRouting;
    Ipv4ListRoutingHelper list;
    list.Add(staticRouting, 0);
    list.Add(olsr, 10);

    InternetStackHelper routerStack;
    routerStack.SetRoutingHelper(list);
    for (int i = 1; i <= 5; i++)
    {
        routerStack.Install(r[i]);
    }

    // hosts only use a default route
    InternetStackHelper hostStack;
    hostStack.SetRoutingHelper(staticRouting);
    hostStack.Install(hostA);
    hostStack.Install(hostB);

    // LAN addresses (router = .1, host = .2)
    Ipv4AddressHelper address;
    address.SetBase("10.33.1.0", "255.255.255.0");
    address.Assign(a1.Get(0));
    address.Assign(a2.Get(0));
    address.SetBase("10.33.4.0", "255.255.255.0");
    address.Assign(b1.Get(0));
    address.Assign(b2.Get(0));

    // router links (the first router of each pair gets .1)
    int from[5] = {1, 2, 1, 3, 4};
    int to[5] = {2, 4, 3, 5, 5};
    string subnet[5] = {"10.33.12.0", "10.33.24.0", "10.33.13.0", "10.33.35.0", "10.33.45.0"};
    NetDeviceContainer links[5];
    for (int i = 0; i < 5; i++)
    {
        links[i] = p2p.Install(r[from[i]], r[to[i]]);
        address.SetBase(subnet[i].c_str(), "255.255.255.252");
        address.Assign(links[i]);
    }
    // links[0] is R1-R2 and links[1] is R2-R4

    // default routes of the hosts
    staticRouting.GetStaticRouting(hostA->GetObject<Ipv4>())
        ->SetDefaultRoute(Ipv4Address("10.33.1.1"), 1);
    staticRouting.GetStaticRouting(hostB->GetObject<Ipv4>())
        ->SetDefaultRoute(Ipv4Address("10.33.4.1"), 1);

    // R1 and R4 advertise their LANs to the other OLSR routers (HNA messages)
    r[1]->GetObject<olsr::RoutingProtocol>()->AddHostNetworkAssociation(
        Ipv4Address("10.33.1.0"), Ipv4Mask("255.255.255.0"));
    r[4]->GetObject<olsr::RoutingProtocol>()->AddHostNetworkAssociation(
        Ipv4Address("10.33.4.0"), Ipv4Mask("255.255.255.0"));

    // failures and restores
    Simulator::Schedule(Seconds(firstFail), &LinkDown, links[1], "R2-R4");
    Simulator::Schedule(Seconds(32.0), &LinkUp, links[1], "R2-R4");
    Simulator::Schedule(Seconds(50.0), &LinkDown, links[0], "R1-R2");
    Simulator::Schedule(Seconds(62.0), &LinkUp, links[0], "R1-R2");

    // OLSR routing tables of the routers at 16, 28, 40, 58 and 74 s
    Ptr<OutputStreamWrapper> routesFile = Create<OutputStreamWrapper>("olsr-routes.txt", ios::out);
    double times[5] = {16.0, 28.0, 40.0, 58.0, 74.0};
    for (int t = 0; t < 5; t++)
    {
        for (int i = 1; i <= 5; i++)
        {
            olsr.PrintRoutingTableAt(Seconds(times[t]), r[i], routesFile);
        }
    }

    // receiver on Host B
    PacketSinkHelper sinkHelper("ns3::TcpSocketFactory",
                                InetSocketAddress(Ipv4Address::GetAny(), 5000));
    ApplicationContainer sinkApp = sinkHelper.Install(hostB);
    sinkApp.Start(Seconds(1.0));
    sinkApp.Stop(Seconds(140.0));
    sink = DynamicCast<PacketSink>(sinkApp.Get(0));

    // sender on Host A
    BulkSendHelper sender("ns3::TcpSocketFactory", InetSocketAddress(Ipv4Address("10.33.4.2"), 5000));
    sender.SetAttribute("MaxBytes", UintegerValue(180 * 1024 * 1024));
    sender.SetAttribute("SendSize", UintegerValue(1448));
    ApplicationContainer sendApp = sender.Install(hostA);
    sendApp.Start(Seconds(1.2));
    sendApp.Stop(Seconds(140.0));

    Simulator::Schedule(Seconds(2.0), &PrintProgress);

    FlowMonitorHelper flowHelper;
    Ptr<FlowMonitor> monitor = flowHelper.InstallAll();

    cout << "First failure at " << firstFail << " s" << endl;
    Simulator::Stop(Seconds(140.0));
    Simulator::Run();

    // ---------- results ----------
    cout << endl;
    cout << "MaxBytes      = " << 180 * 1024 * 1024 << " bytes (180 MiB)" << endl;
    cout << "BytesReceived = " << sink->GetTotalRx() << " bytes" << endl;

    // FlowMonitor (only TCP flows, OLSR packets are skipped)
    cout << endl << "FlowMonitor summary" << endl;
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowHelper.GetClassifier());
    map<FlowId, FlowMonitor::FlowStats> stats = monitor->GetFlowStats();
    for (auto it = stats.begin(); it != stats.end(); it++)
    {
        Ipv4FlowClassifier::FiveTuple t = classifier->FindFlow(it->first);
        if (t.protocol != 6)
        {
            continue;
        }
        FlowMonitor::FlowStats s = it->second;

        double time = s.timeLastRxPacket.GetSeconds() - s.timeFirstTxPacket.GetSeconds();
        double throughput = s.rxBytes * 8.0 / time / 1000000.0;
        double delay = s.delaySum.GetSeconds() / s.rxPackets * 1000.0;

        cout << "Flow " << t.sourceAddress << " -> " << t.destinationAddress << endl;
        cout << "  Tx packets = " << s.txPackets << ", Tx bytes = " << s.txBytes << endl;
        cout << "  Rx packets = " << s.rxPackets << ", Rx bytes = " << s.rxBytes << endl;
        cout << "  Lost packets = " << s.lostPackets << endl;
        cout << "  Last packet received at " << s.timeLastRxPacket.GetSeconds() << " s" << endl;
        cout << "  Average delay = " << delay << " ms" << endl;
        cout << "  Throughput = " << throughput << " Mbps" << endl;
    }

    Simulator::Destroy();
    return 0;
}
