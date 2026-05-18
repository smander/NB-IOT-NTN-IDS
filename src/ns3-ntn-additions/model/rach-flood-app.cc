#include "rach-flood-app.h"
#include "ns3/log.h"
#include "ns3/uinteger.h"
#include "ns3/double.h"
#include "ns3/inet6-socket-address.h"
#include "ns3/packet.h"
#include "ns3/simulator.h"

namespace ns3 {

NS_LOG_COMPONENT_DEFINE ("RachFloodApp");
NS_OBJECT_ENSURE_REGISTERED (RachFloodApp);

TypeId RachFloodApp::GetTypeId (void)
{
    static TypeId tid = TypeId ("ns3::RachFloodApp")
        .SetParent<Application> ()
        .SetGroupName ("Applications")
        .AddConstructor<RachFloodApp> ()
        .AddAttribute ("BurstInterval", "Seconds between bursts",
                       DoubleValue (5.0),
                       MakeDoubleAccessor (&RachFloodApp::m_burstInterval),
                       MakeDoubleChecker<double> (0.1))
        .AddAttribute ("AttemptsPerBurst", "Connection attempts per burst",
                       UintegerValue (15),
                       MakeUintegerAccessor (&RachFloodApp::m_attemptsPerBurst),
                       MakeUintegerChecker<uint32_t> (1, 100));
    return tid;
}

RachFloodApp::RachFloodApp () : m_socket (0), m_peerPort (5683), m_burstInterval (5.0), m_attemptsPerBurst (15) {}
RachFloodApp::~RachFloodApp () { m_socket = 0; }
void RachFloodApp::SetRemote (Ipv6Address addr, uint16_t port) { m_peerAddress = addr; m_peerPort = port; }

void RachFloodApp::SendBurst (void)
{
    if (!m_socket)
    {
        m_socket = Socket::CreateSocket (GetNode (), TypeId::LookupByName ("ns3::UdpSocketFactory"));
        m_socket->Connect (Inet6SocketAddress (m_peerAddress, m_peerPort));
    }
    for (uint32_t i = 0; i < m_attemptsPerBurst; i++)
        m_socket->Send (Create<Packet> (40));
    m_sendEvent = Simulator::Schedule (Seconds (m_burstInterval), &RachFloodApp::SendBurst, this);
}

void RachFloodApp::StartApplication (void) { SendBurst (); }
void RachFloodApp::StopApplication (void) { Simulator::Cancel (m_sendEvent); if (m_socket) m_socket->Close (); }

} // namespace ns3
