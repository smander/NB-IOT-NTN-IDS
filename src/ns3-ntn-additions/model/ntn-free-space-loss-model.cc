#include "ntn-free-space-loss-model.h"
#include "ns3/double.h"
#include "ns3/log.h"
#include "ns3/mobility-model.h"
#include <cmath>

namespace ns3 {

NS_LOG_COMPONENT_DEFINE ("NtnFreeSpaceLossModel");
NS_OBJECT_ENSURE_REGISTERED (NtnFreeSpaceLossModel);

TypeId NtnFreeSpaceLossModel::GetTypeId (void)
{
    static TypeId tid = TypeId ("ns3::NtnFreeSpaceLossModel")
        .SetParent<PropagationLossModel> ()
        .SetGroupName ("Propagation")
        .AddConstructor<NtnFreeSpaceLossModel> ()
        .AddAttribute ("Frequency", "Carrier frequency in Hz",
                       DoubleValue (900e6),
                       MakeDoubleAccessor (&NtnFreeSpaceLossModel::m_frequency),
                       MakeDoubleChecker<double> ())
        .AddAttribute ("AtmosphericLoss", "Atmospheric loss in dB at zenith",
                       DoubleValue (0.5),
                       MakeDoubleAccessor (&NtnFreeSpaceLossModel::m_atmosphericLoss),
                       MakeDoubleChecker<double> ());
    return tid;
}

NtnFreeSpaceLossModel::NtnFreeSpaceLossModel () : m_frequency (900e6), m_atmosphericLoss (0.5) {}
NtnFreeSpaceLossModel::~NtnFreeSpaceLossModel () {}

double NtnFreeSpaceLossModel::DoCalcRxPower (double txPowerDbm, Ptr<MobilityModel> a, Ptr<MobilityModel> b) const
{
    Vector posA = a->GetPosition (), posB = b->GetPosition ();
    double dx = posA.x - posB.x, dy = posA.y - posB.y, dz = posA.z - posB.z;
    double distM = std::sqrt (dx*dx + dy*dy + dz*dz) * 1000.0;
    if (distM < 1.0) distM = 1.0;
    double fsplDb = 20.0 * std::log10 (distM) + 20.0 * std::log10 (m_frequency) - 147.55;
    double atmoDb = m_atmosphericLoss * 2.0;
    return txPowerDbm - fsplDb - atmoDb;
}

int64_t NtnFreeSpaceLossModel::DoAssignStreams (int64_t stream) { return 0; }

} // namespace ns3
