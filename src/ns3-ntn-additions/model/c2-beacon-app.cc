#include "c2-beacon-app.h"
#include "ns3/log.h"
#include "ns3/uinteger.h"
#include "ns3/double.h"
#include "ns3/inet6-socket-address.h"
#include "ns3/packet.h"
#include "ns3/simulator.h"

namespace ns3 {

NS_LOG_COMPONENT_DEFINE ("C2BeaconApp");
NS_OBJECT_ENSURE_REGISTERED (C2BeaconApp);

TypeId C2BeaconApp::GetTypeId (void)
{
    static TypeId tid = TypeId ("ns3::C2BeaconApp")
        .SetParent<Application> ()
        .SetGroupName ("Applications")
        .AddConstructor<C2BeaconApp> ()
        .AddAttribute ("BeaconInterval", "Seconds between beacons",
                       DoubleValue (30.0),
                       MakeDoubleAccessor (&C2BeaconApp::m_beaconInterval),
                       MakeDoubleChecker<double> (0.1))
        .AddAttribute ("PayloadSize", "Beacon payload bytes",
                       UintegerValue (20),
                       MakeUintegerAccessor (&C2BeaconApp::m_payloadSize),
                       MakeUintegerChecker<uint32_t> (1, 200))
        .AddAttribute ("DestPort", "C2 server port",
                       UintegerValue (4444),
                       MakeUintegerAccessor (&C2BeaconApp::m_peerPort),
                       MakeUintegerChecker<uint16_t> ());
    return tid;
}

C2BeaconApp::C2BeaconApp () : m_socket (0), m_peerPort (4444), m_beaconInterval (30.0), m_payloadSize (20) {}
C2BeaconApp::~C2BeaconApp () { m_socket = 0; }
void C2BeaconApp::SetRemote (Ipv6Address addr, uint16_t port) { m_peerAddress = addr; m_peerPort = port; }

void C2BeaconApp::SendBeacon (void)
{
    if (!m_socket)
    {
        m_socket = Socket::CreateSocket (GetNode (), TypeId::LookupByName ("ns3::UdpSocketFactory"));
        m_socket->Connect (Inet6SocketAddress (m_peerAddress, m_peerPort));
    }
    m_socket->Send (Create<Packet> (m_payloadSize));
    m_sendEvent = Simulator::Schedule (Seconds (m_beaconInterval), &C2BeaconApp::SendBeacon, this);
}

void C2BeaconApp::StartApplication (void) { SendBeacon (); }
void C2BeaconApp::StopApplication (void) { Simulator::Cancel (m_sendEvent); if (m_socket) m_socket->Close (); }

} // namespace ns3
