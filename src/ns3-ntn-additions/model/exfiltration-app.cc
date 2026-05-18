#include "exfiltration-app.h"
#include "ns3/log.h"
#include "ns3/uinteger.h"
#include "ns3/double.h"
#include "ns3/inet6-socket-address.h"
#include "ns3/packet.h"
#include "ns3/simulator.h"

namespace ns3 {

NS_LOG_COMPONENT_DEFINE ("ExfiltrationApp");
NS_OBJECT_ENSURE_REGISTERED (ExfiltrationApp);

TypeId ExfiltrationApp::GetTypeId (void)
{
    static TypeId tid = TypeId ("ns3::ExfiltrationApp")
        .SetParent<Application> ()
        .SetGroupName ("Applications")
        .AddConstructor<ExfiltrationApp> ()
        .AddAttribute ("SendInterval", "Seconds between exfil packets",
                       DoubleValue (10.0),
                       MakeDoubleAccessor (&ExfiltrationApp::m_sendInterval),
                       MakeDoubleChecker<double> (0.1))
        .AddAttribute ("PayloadSize", "Exfil payload bytes",
                       UintegerValue (800),
                       MakeUintegerAccessor (&ExfiltrationApp::m_payloadSize),
                       MakeUintegerChecker<uint32_t> (100, 1500))
        .AddAttribute ("DestPort", "Exfil destination port",
                       UintegerValue (8443),
                       MakeUintegerAccessor (&ExfiltrationApp::m_peerPort),
                       MakeUintegerChecker<uint16_t> ());
    return tid;
}

ExfiltrationApp::ExfiltrationApp () : m_socket (0), m_peerPort (8443), m_sendInterval (10.0), m_payloadSize (800) {}
ExfiltrationApp::~ExfiltrationApp () { m_socket = 0; }
void ExfiltrationApp::SetRemote (Ipv6Address addr, uint16_t port) { m_peerAddress = addr; m_peerPort = port; }

void ExfiltrationApp::SendExfil (void)
{
    if (!m_socket)
    {
        m_socket = Socket::CreateSocket (GetNode (), TypeId::LookupByName ("ns3::UdpSocketFactory"));
        m_socket->Connect (Inet6SocketAddress (m_peerAddress, m_peerPort));
    }
    m_socket->Send (Create<Packet> (m_payloadSize));
    m_sendEvent = Simulator::Schedule (Seconds (m_sendInterval), &ExfiltrationApp::SendExfil, this);
}

void ExfiltrationApp::StartApplication (void) { SendExfil (); }
void ExfiltrationApp::StopApplication (void) { Simulator::Cancel (m_sendEvent); if (m_socket) m_socket->Close (); }

} // namespace ns3
