
#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/flow-monitor-module.h"
#include <fstream>
using namespace ns3;

NS_LOG_COMPONENT_DEFINE ("InterASRoutingPartE");

std::ofstream g_rxLog;

void
RxTrace (Ptr<const Packet> packet, const Address &from)
{
  double t = Simulator::Now ().GetSeconds ();
  g_rxLog << t << "," << packet->GetSize () << std::endl;
  std::cout << "At time " << t << "s R5 received " << packet->GetSize ()
            << " bytes from " << InetSocketAddress::ConvertFrom (from).GetIpv4 ()
            << std::endl;
}

void
TxTrace (Ptr<const Packet> packet)
{
  std::cout << "At time " << Simulator::Now ().GetSeconds ()
            << "s R1 sent " << packet->GetSize () << " bytes" << std::endl;
}

int main (int argc, char *argv[])
{
  Time::SetResolution (Time::NS);
  CommandLine cmd;
  cmd.Parse (argc, argv);

  LogComponentEnable ("InterASRoutingPartE", LOG_LEVEL_INFO);
  NS_LOG_INFO ("Starting Part E: dual-path rerouting study (5 routers)...");

  NodeContainer routers;
  routers.Create (5);   // 0=R1, 1=R2, 2=R3, 3=R4, 4=R5

  InternetStackHelper internet;
  internet.Install (routers);

  // ---- Path A: R1-R2-R3-R5 (3 hops), faster/lower-delay links ----
  PointToPointHelper p2p12;
  p2p12.SetDeviceAttribute ("DataRate", StringValue ("10Mbps"));
  p2p12.SetChannelAttribute ("Delay", StringValue ("1ms"));
  NetDeviceContainer d12 = p2p12.Install (routers.Get (0), routers.Get (1));

  PointToPointHelper p2p23;
  p2p23.SetDeviceAttribute ("DataRate", StringValue ("10Mbps"));
  p2p23.SetChannelAttribute ("Delay", StringValue ("1ms"));
  NetDeviceContainer d23 = p2p23.Install (routers.Get (1), routers.Get (2));

  PointToPointHelper p2p35;
  p2p35.SetDeviceAttribute ("DataRate", StringValue ("10Mbps"));
  p2p35.SetChannelAttribute ("Delay", StringValue ("1ms"));
  NetDeviceContainer d35 = p2p35.Install (routers.Get (2), routers.Get (4));

  // ---- Path B: R1-R4-R5 (2 hops), slower/higher-delay links ----
  PointToPointHelper p2p14;
  p2p14.SetDeviceAttribute ("DataRate", StringValue ("4Mbps"));
  p2p14.SetChannelAttribute ("Delay", StringValue ("5ms"));
  NetDeviceContainer d14 = p2p14.Install (routers.Get (0), routers.Get (3));

  PointToPointHelper p2p45;
  p2p45.SetDeviceAttribute ("DataRate", StringValue ("4Mbps"));
  p2p45.SetChannelAttribute ("Delay", StringValue ("5ms"));
  NetDeviceContainer d45 = p2p45.Install (routers.Get (3), routers.Get (4));

  Ipv4AddressHelper ipv4;
  ipv4.SetBase ("10.1.1.0", "255.255.255.0");
  Ipv4InterfaceContainer i12 = ipv4.Assign (d12);
  ipv4.SetBase ("10.1.2.0", "255.255.255.0");
  Ipv4InterfaceContainer i23 = ipv4.Assign (d23);
  ipv4.SetBase ("10.1.3.0", "255.255.255.0");
  Ipv4InterfaceContainer i35 = ipv4.Assign (d35);
  ipv4.SetBase ("10.2.1.0", "255.255.255.0");
  Ipv4InterfaceContainer i14 = ipv4.Assign (d14);
  ipv4.SetBase ("10.2.2.0", "255.255.255.0");
  Ipv4InterfaceContainer i45 = ipv4.Assign (d45);

  Ipv4GlobalRoutingHelper::PopulateRoutingTables ();

  // ---- Continuous UDP traffic R1 -> R5, whole run ----
  uint16_t port = 9091;
  PacketSinkHelper sink ("ns3::UdpSocketFactory",
                          InetSocketAddress (Ipv4Address::GetAny (), port));
  ApplicationContainer sinkApp = sink.Install (routers.Get (4));
  sinkApp.Start (Seconds (0.5));
  sinkApp.Stop (Seconds (15.0));

  Ptr<PacketSink> sinkPtr = DynamicCast<PacketSink> (sinkApp.Get (0));
  g_rxLog.open ("partE-rx-log.txt");
  g_rxLog << "time_s,packet_bytes" << std::endl;
  sinkPtr->TraceConnectWithoutContext ("Rx", MakeCallback (&RxTrace));

  OnOffHelper onoff ("ns3::UdpSocketFactory",
                      InetSocketAddress (i45.GetAddress (1), port));
  onoff.SetAttribute ("OnTime", StringValue ("ns3::ConstantRandomVariable[Constant=1000]"));
  onoff.SetAttribute ("OffTime", StringValue ("ns3::ConstantRandomVariable[Constant=0]"));
  onoff.SetAttribute ("DataRate", StringValue ("300kbps"));
  onoff.SetAttribute ("PacketSize", UintegerValue (512));
  ApplicationContainer clientApp = onoff.Install (routers.Get (0));
  clientApp.Start (Seconds (1.0));
  clientApp.Stop (Seconds (15.0));
  Ptr<OnOffApplication> onoffPtr = DynamicCast<OnOffApplication> (clientApp.Get (0));
  onoffPtr->TraceConnectWithoutContext ("Tx", MakeCallback (&TxTrace));

  // ---- Failure: bring down R1-R4 (part of the default active Path B) ----
  Ptr<Ipv4> ipv4R1 = routers.Get (0)->GetObject<Ipv4> ();
  Ptr<Ipv4> ipv4R4 = routers.Get (3)->GetObject<Ipv4> ();
  uint32_t ifR1toR4 = ipv4R1->GetInterfaceForDevice (d14.Get (0));
  uint32_t ifR4toR1 = ipv4R4->GetInterfaceForDevice (d14.Get (1));

  Simulator::Schedule (Seconds (6.0), &Ipv4::SetDown, ipv4R1, ifR1toR4);
  Simulator::Schedule (Seconds (6.0), &Ipv4::SetDown, ipv4R4, ifR4toR1);
  Simulator::Schedule (Seconds (6.001), &Ipv4GlobalRoutingHelper::RecomputeRoutingTables);

  Simulator::Schedule (Seconds (9.0), &Ipv4::SetUp, ipv4R1, ifR1toR4);
  Simulator::Schedule (Seconds (9.0), &Ipv4::SetUp, ipv4R4, ifR4toR1);
  Simulator::Schedule (Seconds (9.001), &Ipv4GlobalRoutingHelper::RecomputeRoutingTables);

  Simulator::Schedule (Seconds (6.0), [] () {
    std::cout << ">>> At time 6s: R1-R4 link FAILS <<<" << std::endl;
  });
  Simulator::Schedule (Seconds (9.0), [] () {
    std::cout << ">>> At time 9s: R1-R4 link RESTORED <<<" << std::endl;
  });

  // ---- Dump routing tables at key moments so route changes are visible ----
  Ptr<OutputStreamWrapper> routeStream =
      Create<OutputStreamWrapper> ("partE-routing-tables.txt", std::ios::out);
  Ipv4GlobalRoutingHelper g;
  for (double t : {5.0, 6.5, 8.5, 9.5})
    {
      g.PrintRoutingTableAllAt (Seconds (t), routeStream);
    }

  FlowMonitorHelper flowmon;
  Ptr<FlowMonitor> monitor = flowmon.InstallAll ();

  Simulator::Stop (Seconds (16.0));
  Simulator::Run ();

  monitor->SerializeToXmlFile ("interas-partE-results.xml", true, true);
  g_rxLog.close ();

  Simulator::Destroy ();
  return 0;
}


