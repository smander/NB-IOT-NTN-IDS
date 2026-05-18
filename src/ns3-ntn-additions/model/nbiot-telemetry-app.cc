#include "nbiot-telemetry-app.h"
#include "ns3/log.h"
#include "ns3/uinteger.h"
#include "ns3/double.h"
#include "ns3/inet6-socket-address.h"
#include "ns3/packet.h"
#include "ns3/simulator.h"

namespace ns3 {

NS_LOG_COMPONENT_DEFINE ("NbIotTelemetryApp");
NS_OBJECT_ENSURE_REGISTERED (NbIotTelemetryApp);

TypeId NbIotTelemetryApp::GetTypeId (void)
{
    static TypeId tid = TypeId ("ns3::NbIotTelemetryApp")
        .SetParent<Application> ()
        .SetGroupName ("Applications")
        .AddConstructor<NbIotTelemetryApp> ()
        .AddAttribute ("Interval", "Mean interval between sends (seconds)",
                       DoubleValue (300.0),
                       MakeDoubleAccessor (&NbIotTelemetryApp::m_interval),
                       MakeDoubleChecker<double> (1.0))
        .AddAttribute ("PayloadSize", "Sensor payload size (bytes)",
                       UintegerValue (50),
                       MakeUintegerAccessor (&NbIotTelemetryApp::m_payloadSize),
                       MakeUintegerChecker<uint32_t> (1, 1500));
    return tid;
}

NbIotTelemetryApp::NbIotTelemetryApp ()
    : m_socket (0), m_peerPort (5683), m_interval (300.0),
      m_payloadSize (50), m_sent (0), m_coapMsgId (0)
{
    m_intervalJitter = CreateObject<UniformRandomVariable> ();
    m_intervalJitter->SetAttribute ("Min", DoubleValue (0.8));
    m_intervalJitter->SetAttribute ("Max", DoubleValue (1.2));
}

NbIotTelemetryApp::~NbIotTelemetryApp () { m_socket = 0; }

void NbIotTelemetryApp::SetRemote (Ipv6Address addr, uint16_t port)
{ m_peerAddress = addr; m_peerPort = port; }

void NbIotTelemetryApp::SendTelemetry (void)
{
    // CoAP POST: Ver=1, Type=NON, TKL=2, Code=POST(0x02)
    uint32_t totalSize = 4 + 2 + m_payloadSize; // CoAP hdr + token + payload
    Ptr<Packet> p = Create<Packet> (totalSize);
    m_socket->Send (p);
    m_sent++;
    m_coapMsgId++;
    ScheduleNext ();
}

void NbIotTelemetryApp::ScheduleNext (void)
{
    double jitter = m_intervalJitter->GetValue ();
    m_sendEvent = Simulator::Schedule (Seconds (m_interval * jitter),
                                       &NbIotTelemetryApp::SendTelemetry, this);
}

void NbIotTelemetryApp::StartApplication (void)
{
    if (!m_socket)
    {
        m_socket = Socket::CreateSocket (GetNode (), TypeId::LookupByName ("ns3::UdpSocketFactory"));
        m_socket->Connect (Inet6SocketAddress (m_peerAddress, m_peerPort));
    }
    ScheduleNext ();
}

void NbIotTelemetryApp::StopApplication (void)
{
    Simulator::Cancel (m_sendEvent);
    if (m_socket) m_socket->Close ();
}

} // namespace ns3
