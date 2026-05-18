#include "flood-attack-app.h"
#include "ns3/log.h"
#include "ns3/uinteger.h"
#include "ns3/double.h"
#include "ns3/inet6-socket-address.h"
#include "ns3/packet.h"
#include "ns3/simulator.h"

namespace ns3 {

NS_LOG_COMPONENT_DEFINE ("FloodAttackApp");
NS_OBJECT_ENSURE_REGISTERED (FloodAttackApp);

TypeId FloodAttackApp::GetTypeId (void)
{
    static TypeId tid = TypeId ("ns3::FloodAttackApp")
        .SetParent<Application> ()
        .SetGroupName ("Applications")
        .AddConstructor<FloodAttackApp> ()
        .AddAttribute ("PacketRate", "Packets per second",
                       DoubleValue (50.0),
                       MakeDoubleAccessor (&FloodAttackApp::m_packetRate),
                       MakeDoubleChecker<double> (0.1))
        .AddAttribute ("PacketSize", "Flood packet size (bytes)",
                       UintegerValue (40),
                       MakeUintegerAccessor (&FloodAttackApp::m_packetSize),
                       MakeUintegerChecker<uint32_t> (1, 1500));
    return tid;
}

FloodAttackApp::FloodAttackApp () : m_socket (0), m_packetRate (50.0), m_packetSize (40)
{
    m_portRng = CreateObject<UniformRandomVariable> ();
    m_portRng->SetAttribute ("Min", DoubleValue (1.0));
    m_portRng->SetAttribute ("Max", DoubleValue (65535.0));
}

FloodAttackApp::~FloodAttackApp () { m_socket = 0; }
void FloodAttackApp::SetRemote (Ipv6Address addr) { m_peerAddress = addr; }

void FloodAttackApp::SendFlood (void)
{
    uint16_t dstPort = static_cast<uint16_t> (m_portRng->GetInteger ());
    if (!m_socket)
        m_socket = Socket::CreateSocket (GetNode (), TypeId::LookupByName ("ns3::UdpSocketFactory"));
    m_socket->SendTo (Create<Packet> (m_packetSize), 0, Inet6SocketAddress (m_peerAddress, dstPort));
    m_sendEvent = Simulator::Schedule (Seconds (1.0 / m_packetRate), &FloodAttackApp::SendFlood, this);
}

void FloodAttackApp::StartApplication (void) { SendFlood (); }
void FloodAttackApp::StopApplication (void) { Simulator::Cancel (m_sendEvent); if (m_socket) m_socket->Close (); }

} // namespace ns3
