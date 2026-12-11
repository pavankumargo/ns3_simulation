#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/flow-monitor-module.h"
using namespace ns3;

NS_LOG_COMPONENT_DEFINE ("InterASRoutingPartC");

static void
BuildTopology (NodeContainer &routers,
               Ipv4InterfaceContainer &i12,
               Ipv4InterfaceContainer &i23,
               Ipv4InterfaceContainer &i34,
               Ipv4InterfaceContainer &i14,
               NetDeviceContainer &d12,
               NetDeviceContainer &d14,
               const std::string &pcapPrefix)
{
  routers.Create (4);   // 0=AS1, 1=AS2, 2=AS3, 3=AS4

  InternetStackHelper internet;
  internet.Install (routers);

  PointToPointHelper p2p12;
  p2p12.SetDeviceAttribute ("DataRate", StringValue ("8Mbps"));
  p2p12.SetChannelAttribute ("Delay", StringValue ("3ms"));
  d12 = p2p12.Install (routers.Get (0), routers.Get (1));

  PointToPointHelper p2p23;
  p2p23.SetDeviceAttribute ("DataRate", StringValue ("6Mbps"));
  p2p23.SetChannelAttribute ("Delay", StringValue ("4ms"));
  NetDeviceContainer d23 = p2p23.Install (routers.Get (1), routers.Get (2));

  PointToPointHelper p2p34;
  p2p34.SetDeviceAttribute ("DataRate", StringValue ("8Mbps"));
  p2p34.SetChannelAttribute ("Delay", StringValue ("3ms"));
  NetDeviceContainer d34 = p2p34.Install (routers.Get (2), routers.Get (3));

  PointToPointHelper p2p14;
  p2p14.SetDeviceAttribute ("DataRate", StringValue ("20Mbps"));
  p2p14.SetChannelAttribute ("Delay", StringValue ("1ms"));
  d14 = p2p14.Install (routers.Get (0), routers.Get (3));

  Ipv4AddressHelper ipv4;
  ipv4.SetBase ("192.168.1.0", "255.255.255.0");
  i12 = ipv4.Assign (d12);

  ipv4.SetBase ("192.168.2.0", "255.255.255.0");
  i23 = ipv4.Assign (d23);

  ipv4.SetBase ("192.168.3.0", "255.255.255.0");
  i34 = ipv4.Assign (d34);

  ipv4.SetBase ("192.168.4.0", "255.255.255.0");
  i14 = ipv4.Assign (d14);

  p2p12.EnablePcapAll (pcapPrefix, false);
}

static void
InstallTrafficAndRun (NodeContainer &routers, Ipv4InterfaceContainer &i34,
                       const std::string &xmlFile,
                       const std::string &routeTableFile)
{
  
  Ptr<OutputStreamWrapper> routeStream =
      Create<OutputStreamWrapper> (routeTableFile, std::ios::out);
  Ipv4GlobalRoutingHelper g;
  g.PrintRoutingTableAt (Seconds (1.5), routers.Get (0), routeStream);

  g.PrintRoutingTableAt (Seconds (1.5), routers.Get (1), routeStream);
  g.PrintRoutingTableAt (Seconds (1.5), routers.Get (2), routeStream);

  uint16_t port = 8080;
  UdpEchoServerHelper server (port);
  ApplicationContainer apps = server.Install (routers.Get (3));
  apps.Start (Seconds (1.0));
  apps.Stop (Seconds (13.0));

  UdpEchoClientHelper client (i34.GetAddress (1), port);
  client.SetAttribute ("MaxPackets", UintegerValue (8));
  client.SetAttribute ("Interval", TimeValue (Seconds (0.75)));
  client.SetAttribute ("PacketSize", UintegerValue (512));

  apps = client.Install (routers.Get (0));
  apps.Start (Seconds (2.0));
  apps.Stop (Seconds (13.0));

  FlowMonitorHelper flowmon;
  Ptr<FlowMonitor> monitor = flowmon.InstallAll ();

  Simulator::Stop (Seconds (14.0));
  Simulator::Run ();

  monitor->SerializeToXmlFile (xmlFile, true, true);
  Simulator::Destroy ();
}

// Mechanism 1: static HOST route on AS1 forcing traffic via AS2.
static void
RunStaticRouteScenario ()
{
  NS_LOG_INFO ("=== Mechanism 1: static route on AS1 (forces via AS2) ===");

  NodeContainer routers;
  Ipv4InterfaceContainer i12, i23, i34, i14;
  NetDeviceContainer d12, d14;
  BuildTopology (routers, i12, i23, i34, i14, d12, d14, "bgp_partC_static");

  Ptr<Ipv4> ipv4AS1 = routers.Get (0)->GetObject<Ipv4> ();

  Ptr<Ipv4> ipv4AS2 = routers.Get (1)->GetObject<Ipv4> ();
  uint32_t ifAS2toAS1 = ipv4AS2->GetInterfaceForDevice (d12.Get (1));
  ipv4AS2->SetMetric (ifAS2toAS1, 10);


  Ipv4GlobalRoutingHelper::PopulateRoutingTables ();

  uint32_t ifIndexToAS2 = ipv4AS1->GetInterfaceForDevice (d12.Get (0));

  Ipv4Address as2Address = i12.GetAddress (1);       // AS2's address on that link
  Ipv4Address as4HostAddress = i34.GetAddress (1);    // AS4's exact address

  Ipv4StaticRoutingHelper staticRoutingHelper;
  Ptr<Ipv4StaticRouting> staticRoutingAS1 =
      staticRoutingHelper.GetStaticRouting (ipv4AS1);

.
  staticRoutingAS1->AddHostRouteTo (as4HostAddress, as2Address, ifIndexToAS2);

  NS_LOG_INFO ("Static host route installed on AS1: " << as4HostAddress
               << " via " << as2Address << " (interface " << ifIndexToAS2 << ")");

  InstallTrafficAndRun (routers, i34, "interas-partC-static-results.xml",
                         "partC-static-routing-table.txt");
}

// Mechanism 2: raise the interface metric on the AS1-AS4 direct link so
// global routing's shortest-path computation prefers the chain instead.
static void
RunMetricScenario ()
{
  NS_LOG_INFO ("=== Mechanism 2: interface metric on AS1-AS4 link ===");

  NodeContainer routers;
  Ipv4InterfaceContainer i12, i23, i34, i14;
  NetDeviceContainer d12, d14;
  BuildTopology (routers, i12, i23, i34, i14, d12, d14, "bgp_partC_metric");

  Ptr<Ipv4> ipv4AS1 = routers.Get (0)->GetObject<Ipv4> ();
  Ptr<Ipv4> ipv4AS4 = routers.Get (3)->GetObject<Ipv4> ();

  uint32_t ifAS1toAS4 = ipv4AS1->GetInterfaceForDevice (d14.Get (0));
  uint32_t ifAS4toAS1 = ipv4AS4->GetInterfaceForDevice (d14.Get (1));

  ipv4AS1->SetMetric (ifAS1toAS4, 100);
  ipv4AS4->SetMetric (ifAS4toAS1, 100);

  Ipv4GlobalRoutingHelper::PopulateRoutingTables ();

  InstallTrafficAndRun (routers, i34, "interas-partC-metric-results.xml",
                         "partC-metric-routing-table.txt");
}

int main (int argc, char *argv[])
{
  Time::SetResolution (Time::NS);
  CommandLine cmd;
  cmd.Parse (argc, argv);

  LogComponentEnable ("InterASRoutingPartC", LOG_LEVEL_INFO);
  LogComponentEnable ("UdpEchoClientApplication", LOG_LEVEL_INFO);
  LogComponentEnable ("UdpEchoServerApplication", LOG_LEVEL_INFO);

  RunStaticRouteScenario ();
  RunMetricScenario ();

  return 0;
}

