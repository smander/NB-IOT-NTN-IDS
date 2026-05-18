#ifndef IDS_FEATURE_TRACER_H
#define IDS_FEATURE_TRACER_H

#include "ns3/object.h"
#include "ns3/node-container.h"
#include "ns3/packet.h"
#include "ns3/ipv6-header.h"
#include "ns3/udp-header.h"
#include <fstream>
#include <map>

namespace ns3 {

class IdsFeatureTracer : public Object
{
public:
    static TypeId GetTypeId (void);
    IdsFeatureTracer ();
    virtual ~IdsFeatureTracer ();

    void Install (NodeContainer nodes, std::string outputPath, double windowSec = 10.0);
    void SetLabel (uint32_t nodeId, uint8_t label);

private:
    struct WindowState {
        uint32_t pktCount;
        uint32_t byteCount;
        uint32_t connAttempts;
        double windowStart;
    };

    void TxCallback (std::string context, Ptr<const Packet> packet, Ptr<Ipv6> ipv6, uint32_t iface);
    void RxCallback (std::string context, Ptr<const Packet> packet, Ptr<Ipv6> ipv6, uint32_t iface);
    void ProcessPacket (Ptr<const Packet> packet, uint32_t nodeId, uint8_t direction);
    void ResetWindow (uint32_t nodeId);

    std::ofstream m_outFile;
    double m_windowSec;
    std::map<uint32_t, uint8_t> m_labels;
    std::map<uint32_t, WindowState> m_windows;

    uint8_t GetSimulatedNrsrp (uint32_t nodeId) const;
    uint8_t GetSimulatedNrsrq (uint32_t nodeId) const;
    uint8_t GetSimulatedCeLevel (uint32_t nodeId) const;
    uint16_t GetSimulatedTa (uint32_t nodeId) const;
    int8_t GetSimulatedTxPower (uint32_t nodeId) const;
    uint32_t GetSimulatedTaCommon (void) const;
    uint16_t GetSimulatedKOffset (void) const;
};

} // namespace ns3
#endif
