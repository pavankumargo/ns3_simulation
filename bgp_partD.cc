
#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/flow-monitor-module.h"
using namespace ns3;

NS_LOG_COMPONENT_DEFINE ("InterASRoutingPartD");

void
RxTraceD (Ptr<const Packet> packet, const Address &from)
{
  std::cout << "At time " << Simulator::Now ().GetSeconds ()
            << "s server received " << packet->GetSize () << " bytes from "
            << InetSocketAddress::ConvertFrom (from).GetIpv4 () << std::endl;
}

void
TxTraceD (Ptr<const Packet> packet)
{
  std::cout << "At time " << Simulator::Now ().GetSeconds ()
            << "s client sent " << packet->GetSize () << " bytes" << std::endl;
}

Ptr<FlowMonitor> g_monitor;
FlowMonitorHelper g_flowmon;
uint32_t g_snapshotCount = 0;


void
TakeSnapshot ()
{
  g_monitor->CheckForLostPackets ();
  std::ostringstream fname;
  fname << "interas-partD-snapshot-" << g_snapshotCount << ".xml";
  g_monitor->SerializeToXmlFile (fname.str (), true, true);
  g_snapshotCount++;

  if (Simulator::Now () < Seconds (15.0))
    {
      Simulator::Schedule (Seconds (1.0), &TakeSnapshot);
    }
}

int main (int argc, char *argv[])
{
  Time::SetResolution (Time::NS);
  CommandLine cmd;
  cmd.Parse (argc, argv);

  LogComponentEnable ("InterASRoutingPartD", LOG_LEVEL_INFO);

  NS_LOG_INFO ("Starting Inter-AS routing simulation - Part D "
               "(link failure/recovery on AS1-AS4)...");

  NodeContainer routers;
  routers.Create (4);   // 0=AS1, 1=AS2, 2=AS3, 3=AS4

  InternetStackHelper internet;
  internet.Install (routers);

  PointToPointHelper p2p12;
  p2p12.SetDeviceAttribute ("DataRate", StringValue ("8Mbps"));
  p2p12.SetChannelAttribute ("Delay", StringValue ("3ms"));
  NetDeviceContainer d12 = p2p12.Install (routers.Get (0), routers.Get (1));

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
  NetDeviceContainer d14 = p2p14.Install (routers.Get (0), routers.Get (3));

  Ipv4AddressHelper ipv4;
  ipv4.SetBase ("192.168.1.0", "255.255.255.0");
  Ipv4InterfaceContainer i12 = ipv4.Assign (d12);

  ipv4.SetBase ("192.168.2.0", "255.255.255.0");
  Ipv4InterfaceContainer i23 = ipv4.Assign (d23);

  ipv4.SetBase ("192.168.3.0", "255.255.255.0");
  Ipv4InterfaceContainer i34 = ipv4.Assign (d34);

  ipv4.SetBase ("192.168.4.0", "255.255.255.0");
  Ipv4InterfaceContainer i14 = ipv4.Assign (d14);

  Ipv4GlobalRoutingHelper::PopulateRoutingTables ();

  // ---- Continuous traffic: AS1 -> AS4, whole run ----
  uint16_t port = 9090;
  PacketSinkHelper sink ("ns3::UdpSocketFactory",
                          InetSocketAddress (Ipv4Address::GetAny (), port));
  ApplicationContainer sinkApp = sink.Install (routers.Get (3));
  sinkApp.Start (Seconds (0.5));
  sinkApp.Stop (Seconds (15.0));
  Ptr<PacketSink> sinkPtr = DynamicCast<PacketSink> (sinkApp.Get (0));
  sinkPtr->TraceConnectWithoutContext ("Rx", MakeCallback (&RxTraceD));

  OnOffHelper onoff ("ns3::UdpSocketFactory",
                      InetSocketAddress (i34.GetAddress (1), port));
  onoff.SetAttribute ("OnTime", StringValue ("ns3::ConstantRandomVariable[Constant=1000]"));
  onoff.SetAttribute ("OffTime", StringValue ("ns3::ConstantRandomVariable[Constant=0]"));
  onoff.SetAttribute ("DataRate", StringValue ("500kbps"));
  onoff.SetAttribute ("PacketSize", UintegerValue (512));
  ApplicationContainer clientApp = onoff.Install (routers.Get (0));
  clientApp.Start (Seconds (1.0));
  clientApp.Stop (Seconds (15.0));
  Ptr<OnOffApplication> onoffPtr = DynamicCast<OnOffApplication> (clientApp.Get (0));
  onoffPtr->TraceConnectWithoutContext ("Tx", MakeCallback (&TxTraceD));

  Simulator::Schedule (Seconds (6.0), [] () {
    std::cout << ">>> At time 6s: AS1-AS4 direct link FAILS <<<" << std::endl;
  });
  Simulator::Schedule (Seconds (9.0), [] () {
    std::cout << ">>> At time 9s: AS1-AS4 direct link RESTORED <<<" << std::endl;
  });

  // ---- Schedule the failure: AS1-AS4 link down at t=6s, up at t=9s ----
  Ptr<Ipv4> ipv4AS1 = routers.Get (0)->GetObject<Ipv4> ();
  Ptr<Ipv4> ipv4AS4 = routers.Get (3)->GetObject<Ipv4> ();
  uint32_t ifAS1toAS4 = ipv4AS1->GetInterfaceForDevice (d14.Get (0));
  uint32_t ifAS4toAS1 = ipv4AS4->GetInterfaceForDevice (d14.Get (1));

  Simulator::Schedule (Seconds (6.0), &Ipv4::SetDown, ipv4AS1, ifAS1toAS4);
  Simulator::Schedule (Seconds (6.0), &Ipv4::SetDown, ipv4AS4, ifAS4toAS1);

  Simulator::Schedule (Seconds (6.001), &Ipv4GlobalRoutingHelper::RecomputeRoutingTables);

  Simulator::Schedule (Seconds (9.0), &Ipv4::SetUp, ipv4AS1, ifAS1toAS4);
  Simulator::Schedule (Seconds (9.0), &Ipv4::SetUp, ipv4AS4, ifAS4toAS1);
  Simulator::Schedule (Seconds (9.001), &Ipv4GlobalRoutingHelper::RecomputeRoutingTables);

  g_monitor = g_flowmon.InstallAll ();
  Simulator::Schedule (Seconds (0.0), &TakeSnapshot);

  Simulator::Stop (Seconds (16.0));
  Simulator::Run ();

  g_monitor->CheckForLostPackets ();
  g_monitor->SerializeToXmlFile ("interas-partD-results.xml", true, true);

  Simulator::Destroy ();
  return 0;
}
