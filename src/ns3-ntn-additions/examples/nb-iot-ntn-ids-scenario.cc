/**
 * \file nb-iot-ntn-ids-scenario.cc
 * \brief Full NB-IoT NTN IDS dataset generation scenario.
 *
 * Creates 20 UE nodes (15 benign + 5 attack), 1 LEO satellite,
 * runs for 7 simulated days, outputs 20-feature IDS dataset CSV.
 *
 * Usage:
 *   ./ns3 run nb-iot-ntn-ids-scenario -- \
 *     --duration=604800 --numUes=20 --numAttackers=5 \
 *     --output=dataset.csv
 */

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/mobility-module.h"
#include "ns3/applications-module.h"
#include "ns3/point-to-point-module.h"

// NTN module
#include "../model/leo-satellite-mobility-model.h"
#include "../model/ntn-propagation-delay-model.h"
#include "../model/ntn-free-space-loss-model.h"
#include "../model/nbiot-telemetry-app.h"
#include "../model/flood-attack-app.h"
#include "../model/c2-beacon-app.h"
#include "../model/rach-flood-app.h"
#include "../model/spoofing-app.h"
#include "../model/exfiltration-app.h"
#include "../model/ids-feature-tracer.h"
#include "../helper/ntn-helper.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE ("NbIotNtnIdsScenario");

int
main (int argc, char *argv[])
{
    // Default parameters
    double duration = 604800.0;      // 7 days in seconds
    uint32_t numUes = 20;
    uint32_t numAttackers = 5;
    double radiusKm = 50.0;
    double altitudeKm = 600.0;
    double inclinationDeg = 86.4;
    std::string outputPath = "dataset.csv";
    double telemetryInterval = 300.0; // 5 minutes
    uint32_t telemetryPayload = 50;

    // Command line arguments
    CommandLine cmd;
    cmd.AddValue ("duration", "Simulation duration in seconds", duration);
    cmd.AddValue ("numUes", "Total number of UE nodes", numUes);
    cmd.AddValue ("numAttackers", "Number of attacker nodes (must be <= numUes)", numAttackers);
    cmd.AddValue ("radius", "UE placement radius in km", radiusKm);
    cmd.AddValue ("altitude", "Satellite altitude in km", altitudeKm);
    cmd.AddValue ("inclination", "Satellite orbit inclination in degrees", inclinationDeg);
    cmd.AddValue ("output", "Output CSV file path", outputPath);
    cmd.AddValue ("interval", "Telemetry interval in seconds", telemetryInterval);
    cmd.AddValue ("payload", "Telemetry payload size in bytes", telemetryPayload);
    cmd.Parse (argc, argv);

    if (numAttackers > numUes)
    {
        NS_LOG_ERROR ("numAttackers must be <= numUes");
        return 1;
    }

    NS_LOG_INFO ("=== NB-IoT NTN IDS Scenario ===");
    NS_LOG_INFO ("Duration: " << duration << "s (" << duration / 86400.0 << " days)");
    NS_LOG_INFO ("UEs: " << numUes << " (" << (numUes - numAttackers) << " benign, "
                 << numAttackers << " attackers)");
    NS_LOG_INFO ("Satellite: " << altitudeKm << "km, " << inclinationDeg << " deg");
    NS_LOG_INFO ("Output: " << outputPath);

    // Create nodes
    NodeContainer ueNodes;
    ueNodes.Create (numUes);

    NodeContainer satNode;
    satNode.Create (1);

    NodeContainer serverNode;
    serverNode.Create (1);

    // Install Internet stack on UEs and server
    InternetStackHelper internet;
    internet.Install (ueNodes);
    internet.Install (serverNode);

    // Set up point-to-point link between satellite and server (ground segment)
    PointToPointHelper p2p;
    p2p.SetDeviceAttribute ("DataRate", StringValue ("100kbps"));
    p2p.SetChannelAttribute ("Delay", StringValue ("2ms"));

    // Connect server to a simple network (UEs connect via satellite relay)
    // For simplicity, use direct UDP connectivity (satellite is transparent relay)
    // In full simulation, this would go through the LTE EPC
    Ipv6AddressHelper ipv6Helper;
    ipv6Helper.SetBase (Ipv6Address ("2001:db8::"), Ipv6Prefix (64));

    // Install satellite and UE positions
    NtnHelper ntnHelper;
    ntnHelper.InstallSatellite (satNode.Get (0), altitudeKm, inclinationDeg);
    ntnHelper.InstallUes (ueNodes, radiusKm);

    // Server address for applications
    Ipv6Address serverAddr ("2001:db8::1");

    // Install benign telemetry on non-attacker UEs
    uint32_t numBenign = numUes - numAttackers;
    NodeContainer benignNodes;
    for (uint32_t i = 0; i < numBenign; i++)
        benignNodes.Add (ueNodes.Get (i));

    ntnHelper.InstallTelemetryApp (benignNodes, serverAddr, telemetryInterval, telemetryPayload);

    // Install attack applications (one type per attacker, cycling through types)
    for (uint32_t i = 0; i < numAttackers; i++)
    {
        uint8_t attackType = (i % 5) + 1; // 1=Flood, 2=C2, 3=RACH, 4=Spoofing, 5=Exfil
        Ptr<Node> attackNode = ueNodes.Get (numBenign + i);
        ntnHelper.InstallAttackApp (attackNode, attackType, serverAddr);
    }

    // Set up IDS feature tracing
    Ptr<IdsFeatureTracer> tracer = CreateObject<IdsFeatureTracer> ();

    // Label benign nodes
    for (uint32_t i = 0; i < numBenign; i++)
        tracer->SetLabel (ueNodes.Get (i)->GetId (), 0); // Benign

    // Label attacker nodes
    for (uint32_t i = 0; i < numAttackers; i++)
    {
        uint8_t attackType = (i % 5) + 1;
        tracer->SetLabel (ueNodes.Get (numBenign + i)->GetId (), attackType);
    }

    tracer->Install (ueNodes, outputPath);

    // Set application start/stop times
    for (uint32_t i = 0; i < ueNodes.GetN (); i++)
    {
        for (uint32_t j = 0; j < ueNodes.Get (i)->GetNApplications (); j++)
        {
            ueNodes.Get (i)->GetApplication (j)->SetStartTime (Seconds (1.0));
            ueNodes.Get (i)->GetApplication (j)->SetStopTime (Seconds (duration));
        }
    }

    // Run simulation
    Simulator::Stop (Seconds (duration + 1.0));
    NS_LOG_INFO ("Starting simulation...");
    Simulator::Run ();
    Simulator::Destroy ();

    NS_LOG_INFO ("Simulation complete. Dataset written to: " << outputPath);

    return 0;
}