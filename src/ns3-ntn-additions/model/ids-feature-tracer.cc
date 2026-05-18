#include "ids-feature-tracer.h"
#include "ns3/log.h"
#include "ns3/simulator.h"
#include "ns3/node.h"
#include "ns3/ipv6-l3-protocol.h"
#include "ns3/config.h"
#include <sstream>

namespace ns3 {

NS_LOG_COMPONENT_DEFINE ("IdsFeatureTracer");
NS_OBJECT_ENSURE_REGISTERED (IdsFeatureTracer);

TypeId IdsFeatureTracer::GetTypeId (void)
{
    static TypeId tid = TypeId ("ns3::IdsFeatureTracer")
        .SetParent<Object> ()
        .SetGroupName ("Applications")
        .AddConstructor<IdsFeatureTracer> ();
    return tid;
}

IdsFeatureTracer::IdsFeatureTracer () : m_windowSec (10.0) {}
IdsFeatureTracer::~IdsFeatureTracer () { if (m_outFile.is_open ()) m_outFile.close (); }

void IdsFeatureTracer::Install (NodeContainer nodes, std::string outputPath, double windowSec)
{
    m_windowSec = windowSec;
    m_outFile.open (outputPath);
    m_outFile << "ip_payload_length,ip_next_header,ip_hop_limit,"
              << "udp_src_port,udp_dst_port,udp_length,"
              << "coap_type,coap_code,coap_tkl,direction,"
              << "nrsrp,nrsrq,ce_level,timing_advance,tx_power,"
              << "ta_common,k_offset,"
              << "window_pkt_count,window_byte_count,window_conn_attempts,"
              << "label" << std::endl;

    for (uint32_t i = 0; i < nodes.GetN (); i++)
    {
        uint32_t nodeId = nodes.Get (i)->GetId ();
        m_windows[nodeId] = {0, 0, 0, 0.0};
        if (m_labels.find (nodeId) == m_labels.end ())
            m_labels[nodeId] = 0;

        std::ostringstream txPath, rxPath;
        txPath << "/NodeList/" << nodeId << "/$ns3::Ipv6L3Protocol/Tx";
        rxPath << "/NodeList/" << nodeId << "/$ns3::Ipv6L3Protocol/Rx";
        Config::Connect (txPath.str (), MakeCallback (&IdsFeatureTracer::TxCallback, this));
        Config::Connect (rxPath.str (), MakeCallback (&IdsFeatureTracer::RxCallback, this));
    }
}

void IdsFeatureTracer::SetLabel (uint32_t nodeId, uint8_t label) { m_labels[nodeId] = label; }

void IdsFeatureTracer::TxCallback (std::string context, Ptr<const Packet> packet, Ptr<Ipv6> ipv6, uint32_t iface)
{
    uint32_t nodeId = 0;
    std::istringstream iss (context);
    std::string token;
    while (std::getline (iss, token, '/'))
        if (token == "NodeList") { std::getline (iss, token, '/'); nodeId = std::stoi (token); break; }
    ProcessPacket (packet, nodeId, 0);
}

void IdsFeatureTracer::RxCallback (std::string context, Ptr<const Packet> packet, Ptr<Ipv6> ipv6, uint32_t iface)
{
    uint32_t nodeId = 0;
    std::istringstream iss (context);
    std::string token;
    while (std::getline (iss, token, '/'))
        if (token == "NodeList") { std::getline (iss, token, '/'); nodeId = std::stoi (token); break; }
    ProcessPacket (packet, nodeId, 1);
}

void IdsFeatureTracer::ProcessPacket (Ptr<const Packet> packet, uint32_t nodeId, uint8_t direction)
{
    double now = Simulator::Now ().GetSeconds ();
    WindowState &ws = m_windows[nodeId];
    if (now - ws.windowStart >= m_windowSec) ResetWindow (nodeId);

    ws.pktCount++;
    ws.byteCount += packet->GetSize ();

    Ipv6Header ipv6Hdr;
    Ptr<Packet> copy = packet->Copy ();
    copy->RemoveHeader (ipv6Hdr);

    uint16_t payloadLength = ipv6Hdr.GetPayloadLength ();
    uint8_t nextHeader = ipv6Hdr.GetNextHeader ();
    uint8_t hopLimit = ipv6Hdr.GetHopLimit ();

    uint16_t srcPort = 0, dstPort = 0, udpLength = 0;
    uint8_t coapType = 0, coapCode = 0, coapTkl = 0;

    if (nextHeader == 17)
    {
        UdpHeader udpHdr;
        copy->RemoveHeader (udpHdr);
        srcPort = udpHdr.GetSourcePort ();
        dstPort = udpHdr.GetDestinationPort ();
        udpLength = payloadLength;

        if (copy->GetSize () >= 4)
        {
            uint8_t coapBuf[4];
            copy->CopyData (coapBuf, 4);
            coapType = (coapBuf[0] >> 4) & 0x03;
            coapTkl = coapBuf[0] & 0x0F;
            coapCode = coapBuf[1];
        }
    }

    uint8_t label = m_labels.count (nodeId) ? m_labels[nodeId] : 0;

    m_outFile << payloadLength << "," << (int)nextHeader << "," << (int)hopLimit << ","
              << srcPort << "," << dstPort << "," << udpLength << ","
              << (int)coapType << "," << (int)coapCode << "," << (int)coapTkl << "," << (int)direction << ","
              << (int)GetSimulatedNrsrp (nodeId) << "," << (int)GetSimulatedNrsrq (nodeId) << ","
              << (int)GetSimulatedCeLevel (nodeId) << "," << GetSimulatedTa (nodeId) << ","
              << (int)GetSimulatedTxPower (nodeId) << ","
              << GetSimulatedTaCommon () << "," << GetSimulatedKOffset () << ","
              << ws.pktCount << "," << ws.byteCount << "," << ws.connAttempts << ","
              << (int)label << std::endl;
}

void IdsFeatureTracer::ResetWindow (uint32_t nodeId)
{
    WindowState &ws = m_windows[nodeId];
    ws.pktCount = 0; ws.byteCount = 0; ws.connAttempts = 0;
    ws.windowStart = Simulator::Now ().GetSeconds ();
}

uint8_t IdsFeatureTracer::GetSimulatedNrsrp (uint32_t nodeId) const { return 50 + (nodeId % 30); }
uint8_t IdsFeatureTracer::GetSimulatedNrsrq (uint32_t nodeId) const { return 20 + (nodeId % 10); }
uint8_t IdsFeatureTracer::GetSimulatedCeLevel (uint32_t nodeId) const { return nodeId % 3; }
uint16_t IdsFeatureTracer::GetSimulatedTa (uint32_t nodeId) const
{
    uint8_t label = m_labels.count (nodeId) ? m_labels.at (nodeId) : 0;
    return (label == 4) ? 800 + (nodeId % 200) : 350 + (nodeId % 100);
}
int8_t IdsFeatureTracer::GetSimulatedTxPower (uint32_t) const { return 14; }
uint32_t IdsFeatureTracer::GetSimulatedTaCommon (void) const { return 130000; }
uint16_t IdsFeatureTracer::GetSimulatedKOffset (void) const { return 20; }

} // namespace ns3
