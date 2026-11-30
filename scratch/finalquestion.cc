// CSCE 3312 - Part (d): ARP and IP Fragmentation Trace Audit

#include "ns3/applications-module.h"
#include "ns3/bridge-module.h"
#include "ns3/core-module.h"
#include "ns3/csma-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"
#include "ns3/point-to-point-module.h"

using namespace ns3;
using namespace std;

// called every time a node sends an IP packet or fragment
void IpTx(string name, Ptr<const Packet> packet, Ptr<Ipv4> ipv4, uint32_t iface)
{
    Ipv4Header h;
    packet->PeekHeader(h);

    int mf = 1;
    if (h.IsLastFragment())
    {
        mf = 0;
    }

    cout << Simulator::Now().GetSeconds() << " s  " << name << " sends: id=" << h.GetIdentification()
         << " offset=" << h.GetFragmentOffset() << " MF=" << mf << " length=" << packet->GetSize()
         << "  (" << h.GetSource() << " > " << h.GetDestination() << ")" << endl;
}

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
    int size = 3000;    // UDP payload size
    int arpQueue = 3;   // packets kept while waiting for an ARP reply (ns-3 default is 3)
    CommandLine cmd;
    cmd.AddValue("size", "UDP echo packet size (bytes)", size);
    cmd.AddValue("arpQueue", "ARP pending queue size", arpQueue);
    cmd.Parse(argc, argv);

    Config::SetDefault("ns3::ArpCache::PendingQueueSize", UintegerValue(arpQueue));

    // real checksums so tcpdump/Wireshark decode the PCAP files cleanly
    GlobalValue::Bind("ChecksumEnabled", BooleanValue(true));

    // show when the echo client and server send and receive
    LogComponentEnable("UdpEchoClientApplication", LOG_LEVEL_INFO);
    LogComponentEnable("UdpEchoServerApplication", LOG_LEVEL_INFO);

    // nodes
    Ptr<Node> hostA = CreateObject<Node>();
    Ptr<Node> r1 = CreateObject<Node>();
    Ptr<Node> r2 = CreateObject<Node>();
    Ptr<Node> r3 = CreateObject<Node>();
    Ptr<Node> hostB = CreateObject<Node>();
    Ptr<Node> switchA = CreateObject<Node>();
    Ptr<Node> switchB = CreateObject<Node>();

    // LAN cables with MTU 4000
    CsmaHelper csma;
    csma.SetChannelAttribute("DataRate", StringValue("100Mbps"));
    csma.SetDeviceAttribute("Mtu", UintegerValue(4000));

    // core links
    PointToPointHelper core1;
    core1.SetDeviceAttribute("DataRate", StringValue("50Mbps"));
    core1.SetDeviceAttribute("Mtu", UintegerValue(1400));

    PointToPointHelper core2;
    core2.SetDeviceAttribute("DataRate", StringValue("50Mbps"));
    core2.SetDeviceAttribute("Mtu", UintegerValue(900));

    BridgeHelper bridge;

    // LAN A: R1 and Host A on Switch A
    NetDeviceContainer a1 = csma.Install(NodeContainer(r1, switchA));
    NetDeviceContainer a2 = csma.Install(NodeContainer(hostA, switchA));
    NetDeviceContainer portsA;
    portsA.Add(a1.Get(1));
    portsA.Add(a2.Get(1));
    bridge.Install(switchA, portsA);
    NetDeviceContainer lanA;
    lanA.Add(a1.Get(0));
    lanA.Add(a2.Get(0));

    // LAN B: R3 and Host B on Switch B
    NetDeviceContainer b1 = csma.Install(NodeContainer(r3, switchB));
    NetDeviceContainer b2 = csma.Install(NodeContainer(hostB, switchB));
    NetDeviceContainer portsB;
    portsB.Add(b1.Get(1));
    portsB.Add(b2.Get(1));
    bridge.Install(switchB, portsB);
    NetDeviceContainer lanB;
    lanB.Add(b1.Get(0));
    lanB.Add(b2.Get(0));

    NetDeviceContainer link1 = core1.Install(r1, r2);
    NetDeviceContainer link2 = core2.Install(r2, r3);

    // static routing only
    Ipv4StaticRoutingHelper staticRouting;
    InternetStackHelper stack;
    stack.SetRoutingHelper(staticRouting);
    stack.Install(hostA);
    stack.Install(r1);
    stack.Install(r2);
    stack.Install(r3);
    stack.Install(hostB);

    // addresses
    Ipv4AddressHelper address;
    address.SetBase("10.66.1.0", "255.255.255.0");
    address.Assign(lanA); // R1 = .1, Host A = .2
    address.SetBase("10.66.12.0", "255.255.255.252");
    address.Assign(link1); // R1 = .1, R2 = .2
    address.SetBase("10.66.23.0", "255.255.255.252");
    address.Assign(link2); // R2 = .1, R3 = .2
    address.SetBase("10.66.3.0", "255.255.255.0");
    address.Assign(lanB); // R3 = .1, Host B = .2

    // static routes
    staticRouting.GetStaticRouting(hostA->GetObject<Ipv4>())
        ->SetDefaultRoute(Ipv4Address("10.66.1.1"), 1);
    staticRouting.GetStaticRouting(hostB->GetObject<Ipv4>())
        ->SetDefaultRoute(Ipv4Address("10.66.3.1"), 1);
    AddRoute(r1, "10.66.3.0", "10.66.12.2"); // R1 to LAN B via R2
    AddRoute(r2, "10.66.1.0", "10.66.12.1"); // R2 to LAN A via R1
    AddRoute(r2, "10.66.3.0", "10.66.23.2"); // R2 to LAN B via R3
    AddRoute(r3, "10.66.1.0", "10.66.23.1"); // R3 to LAN A via R2

    // routing tables on the screen and in a file
    Ptr<OutputStreamWrapper> screen = Create<OutputStreamWrapper>(&cout);
    Ipv4RoutingHelper::PrintRoutingTableAllAt(Seconds(1.5), screen);
    Ptr<OutputStreamWrapper> routesFile = Create<OutputStreamWrapper>("finalquestion-routes.txt", ios::out);
    Ipv4RoutingHelper::PrintRoutingTableAllAt(Seconds(1.5), routesFile);

    // print every packet or fragment sent by the hosts and routers
    hostA->GetObject<Ipv4L3Protocol>()->TraceConnect("Tx", "HostA", MakeCallback(&IpTx));
    r1->GetObject<Ipv4L3Protocol>()->TraceConnect("Tx", "R1", MakeCallback(&IpTx));
    r2->GetObject<Ipv4L3Protocol>()->TraceConnect("Tx", "R2", MakeCallback(&IpTx));
    r3->GetObject<Ipv4L3Protocol>()->TraceConnect("Tx", "R3", MakeCallback(&IpTx));
    hostB->GetObject<Ipv4L3Protocol>()->TraceConnect("Tx", "HostB", MakeCallback(&IpTx));

    // UDP echo server on Host B
    UdpEchoServerHelper server(9);
    ApplicationContainer serverApp = server.Install(hostB);
    serverApp.Start(Seconds(1.0));
    serverApp.Stop(Seconds(12.0));

    // UDP echo client on Host A
    UdpEchoClientHelper client(Ipv4Address("10.66.3.2"), 9);
    client.SetAttribute("MaxPackets", UintegerValue(5));
    client.SetAttribute("Interval", TimeValue(Seconds(1.0)));
    client.SetAttribute("PacketSize", UintegerValue(size));
    ApplicationContainer clientApp = client.Install(hostA);
    clientApp.Start(Seconds(2.0));
    clientApp.Stop(Seconds(12.0));

    // ASCII and PCAP traces on both LANs and both core links
    string name = "fq-" + to_string(size);
    AsciiTraceHelper ascii;
    csma.EnableAscii(ascii.CreateFileStream(name + "-lanA.tr"), lanA);
    csma.EnableAscii(ascii.CreateFileStream(name + "-lanB.tr"), lanB);
    core1.EnableAscii(ascii.CreateFileStream(name + "-core1.tr"), link1);
    core2.EnableAscii(ascii.CreateFileStream(name + "-core2.tr"), link2);
    csma.EnablePcap(name + "-lanA", lanA);
    csma.EnablePcap(name + "-lanB", lanB);
    core1.EnablePcap(name + "-core1", link1);
    core2.EnablePcap(name + "-core2", link2);

    cout << "UDP echo, packet size " << size << " bytes, ARP queue " << arpQueue << endl;

    Simulator::Stop(Seconds(12.0));
    Simulator::Run();
    Simulator::Destroy();
    return 0;
}
