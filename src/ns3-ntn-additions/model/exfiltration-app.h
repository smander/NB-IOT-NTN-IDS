#ifndef EXFILTRATION_APP_H
#define EXFILTRATION_APP_H

#include "ns3/application.h"
#include "ns3/socket.h"
#include "ns3/event-id.h"
#include "ns3/ipv6-address.h"

namespace ns3 {

class ExfiltrationApp : public Application
{
public:
    static TypeId GetTypeId (void);
    ExfiltrationApp ();
    virtual ~ExfiltrationApp ();
    void SetRemote (Ipv6Address addr, uint16_t port);
private:
    virtual void StartApplication (void);
    virtual void StopApplication (void);
    void SendExfil (void);
    Ptr<Socket> m_socket;
    Ipv6Address m_peerAddress;
    uint16_t m_peerPort;
    double m_sendInterval;
    uint32_t m_payloadSize;
    EventId m_sendEvent;
};

} // namespace ns3
#endif
