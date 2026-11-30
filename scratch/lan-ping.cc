// CSCE 3312 - Starting Point: Ping on a CSMA LAN

#include "ns3/bridge-module.h"
#include "ns3/core-module.h"
#include "ns3/csma-module.h"
#include "ns3/internet-apps-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"

using namespace ns3;
using namespace std;

int main(int argc, char* argv[])
{
    // values that can be changed from the command line
    double stopTime = 11.0;
    int size = 72;
    CommandLine cmd;
    cmd.AddValue("stopTime", "Simulation stop time (s)", stopTime);
    cmd.AddValue("size", "Ping payload size (bytes)", size);
    cmd.Parse(argc, argv);

    // show the Ping log lines
    LogComponentEnable("Ping", LOG_LEVEL_INFO);

    // create the two hosts and the switch
    Ptr<Node> n0 = CreateObject<Node>();
    Ptr<Node> n1 = CreateObject<Node>();
    Ptr<Node> sw = CreateObject<Node>();

    // CSMA cables
    CsmaHelper csma;
    csma.SetChannelAttribute("DataRate", StringValue("80Mbps"));
    csma.SetChannelAttribute("Delay", StringValue("8us"));

    // one cable from each host to the switch
    NetDeviceContainer link0 = csma.Install(NodeContainer(n0, sw));
    NetDeviceContainer link1 = csma.Install(NodeContainer(n1, sw));

    // the switch joins its two ports
    NetDeviceContainer switchPorts;
    switchPorts.Add(link0.Get(1));
    switchPorts.Add(link1.Get(1));
    BridgeHelper bridge;
    bridge.Install(sw, switchPorts);

    // IP stack on the hosts only
    InternetStackHelper stack;
    stack.Install(n0);
    stack.Install(n1);

    // n0 = 10.44.7.10 and n1 = 10.44.7.20
    Ipv4AddressHelper address;
    address.SetBase("10.44.7.0", "255.255.255.0", "0.0.0.10");
    address.Assign(link0.Get(0));
    address.SetBase("10.44.7.0", "255.255.255.0", "0.0.0.20");
    address.Assign(link1.Get(0));

    // ping from n0 to n1
    PingHelper ping(Ipv4Address("10.44.7.20"), Ipv4Address("10.44.7.10"));
    ping.SetAttribute("Interval", TimeValue(Seconds(0.8)));
    ping.SetAttribute("Size", UintegerValue(size));
    ping.SetAttribute("Count", UintegerValue(0)); // 0 = keep pinging until stop
    ping.SetAttribute("VerboseMode", EnumValue(Ping::VerboseMode::VERBOSE));

    ApplicationContainer app = ping.Install(n0);
    app.Start(Seconds(0.0));
    app.Stop(Seconds(stopTime));

    cout << "Ping 10.44.7.10 -> 10.44.7.20, payload " << size << " bytes, stop time " << stopTime
         << " s" << endl;

    Simulator::Stop(Seconds(stopTime));
    Simulator::Run();
    Simulator::Destroy();
    return 0;
}
