#include "spoofing-app.h"
#include "ns3/log.h"
#include "ns3/uinteger.h"
#include "ns3/double.h"
#include "ns3/inet6-socket-address.h"
#include "ns3/packet.h"
#include "ns3/simulator.h"

namespace ns3 {

NS_LOG_COMPONENT_DEFINE ("SpoofingApp");
NS_OBJECT_ENSURE_REGISTERED (SpoofingApp);

TypeId SpoofingApp::GetTypeId (void)
{
    static TypeId tid = TypeId ("ns3::SpoofingApp")
        .SetParent<Application> ()
        .SetGroupName ("Applications")
        .AddConstructor<SpoofingApp> ()
        .AddAttribute ("ReplayInterval", "Seconds between replays",
                       DoubleValue (60.0),
                       MakeDoubleAccessor (&SpoofingApp::m_replayInterval),
                       MakeDoubleChecker<double> (1.0))
        .AddAttribute ("PayloadSize", "Replayed payload size",
                       UintegerValue (50),
                       MakeUintegerAccessor (&SpoofingApp::m_payloadSize),
                       MakeUintegerChecker<uint32_t> (1, 500));
    return tid;
}

SpoofingApp::SpoofingApp () : m_socket (0), m_peerPort (5683), m_replayInterval (60.0), m_payloadSize (50) {}
SpoofingApp::~SpoofingApp () { m_socket = 0; }
void SpoofingApp::SetRemote (Ipv6Address addr, uint16_t port) { m_peerAddress = addr; m_peerPort = port; }

void SpoofingApp::SendReplay (void)
{
    if (!m_socket)
    {
        m_socket = Socket::CreateSocket (GetNode (), TypeId::LookupByName ("ns3::UdpSocketFactory"));
        m_socket->Connect (Inet6SocketAddress (m_peerAddress, m_peerPort));
    }
    // Stale CoAP header: TKL=0, fixed MsgID=0x0001 (replay indicator)
    uint8_t coapHdr[4] = {0x40, 0x02, 0x00, 0x01};
    Ptr<Packet> p = Create<Packet> (coapHdr, 4);
    p->AddAtEnd (Create<Packet> (m_payloadSize));
    m_socket->Send (p);
    m_sendEvent = Simulator::Schedule (Seconds (m_replayInterval), &SpoofingApp::SendReplay, this);
}

void SpoofingApp::StartApplication (void) { SendReplay (); }
void SpoofingApp::StopApplication (void) { Simulator::Cancel (m_sendEvent); if (m_socket) m_socket->Close (); }

} // namespace ns3
