# NB-IoT NTN IDS Feature Set Reference

## Overview

This document defines the **real, non-derived, non-aggregated fields** available to an on-device IDS running on a Cortex-M33 (e.g., Nordic nRF9151) inspecting NB-IoT NTN (satellite IoT) traffic. Every field has a specific 3GPP or RFC reference. This is the authoritative reference for dataset generation and IDS feature alignment.

**IDS type:** Layer 3-4 with radio-layer side features
**IDS placement:** On-device, inspecting packets as they pass through the IP/UDP stack
**Protocol scope:** NB-IoT NTN (3GPP Release 17), IP path with CoAP application layer
**Broader context:** 5G NTN (NR NTN) applicability noted in paper, implementation targets NB-IoT NTN

---

## IDS Feature Set (20 features)

### Per-Packet Fields from Protocol Headers (10 features, zero computation cost)

| # | Feature Name | Layer | Size | Values | Reference |
|---|-------------|-------|------|--------|-----------|
| 1 | `ip_payload_length` | L3 IPv6 | 16 bits | 0-65535 octets | RFC 8200, Section 3 |
| 2 | `ip_next_header` | L3 IPv6 | 8 bits | 17=UDP, 6=TCP, 58=ICMPv6 | RFC 8200, Section 3 |
| 3 | `ip_hop_limit` | L3 IPv6 | 8 bits | 0-255 | RFC 8200, Section 3 |
| 4 | `udp_src_port` | L4 UDP | 16 bits | 0-65535 | RFC 768 |
| 5 | `udp_dst_port` | L4 UDP | 16 bits | 5683=CoAP, 5684=CoAPs, other | RFC 768 |
| 6 | `udp_length` | L4 UDP | 16 bits | 8-65535 bytes (header+data) | RFC 768 |
| 7 | `coap_type` | L7 CoAP | 2 bits | 0=CON, 1=NON, 2=ACK, 3=RST | RFC 7252, Section 3 |
| 8 | `coap_code` | L7 CoAP | 8 bits | 0.01=GET, 0.02=POST, 0.03=PUT, 0.04=DELETE, 2.05=Content, etc. | RFC 7252, Section 3 & 12.1 |
| 9 | `coap_tkl` | L7 CoAP | 4 bits | 0-8 (token length in bytes) | RFC 7252, Section 3 |
| 10 | `direction` | Device | 1 bit | 0=uplink, 1=downlink | Device-known |

### Radio-Layer Measurements (5 features, available via modem API)

| # | Feature Name | Layer | Size | Values | Reference |
|---|-------------|-------|------|--------|-----------|
| 11 | `nrsrp` | L1 PHY | 7 bits | Index 0-97, maps to -156 to -44 dBm (1 dB steps) | 3GPP TS 36.214, Section 5.1.26; TS 36.133, Table 9.1.22.9-1 |
| 12 | `nrsrq` | L1 PHY | 6 bits | Index 0-34, maps to -30 to +3 dB (1 dB steps) | 3GPP TS 36.214, Section 5.1.27; TS 36.133, Table 9.1.22.14-1 |
| 13 | `ce_level` | L2 MAC | 2 bits | 0=normal, 1=20dB enhancement, 2=33dB enhancement | 3GPP TS 36.321, Section 5.1.1 |
| 14 | `timing_advance` | L2 MAC CE | 11 bits | 0-1282, each step = 16*Ts (~32.55 ns) | 3GPP TS 36.321, Section 6.1.3.5 |
| 15 | `tx_power` | L1 PHY | ~6 bits | -40 to +23 dBm (power class dependent) | 3GPP TS 36.101, Section 6.2.2F |

### NTN-Specific Fields (2 features, from SIB31-NB broadcast)

| # | Feature Name | Layer | Size | Values | Reference |
|---|-------------|-------|------|--------|-----------|
| 16 | `ta_common` | RRC SIB31 | 32 bits | Common TA for satellite propagation delay, units of Ts | 3GPP TS 36.331, Section 6.7.4 (SystemInformationBlockType31-NB-r17) |
| 17 | `k_offset` | RRC SIB31 | 16 bits | Scheduling offset (2-1023 slots) for propagation compensation | 3GPP TS 36.331, Section 6.7.4; TR 36.763, Section 6.3.1 |

### Window Counters (3 features, trivial on-device state ~7 bytes)

| # | Feature Name | Layer | Size | How Computed | Reset |
|---|-------------|-------|------|-------------|-------|
| 18 | `window_pkt_count` | Device | 16 bits | Increment per packet | Every N seconds |
| 19 | `window_byte_count` | Device | 32 bits | Sum udp_length per packet | Every N seconds |
| 20 | `window_conn_attempts` | Device | 8 bits | Count RACH/attach events | Every N seconds |

---

## Attack Class Mapping (6 classes)

| Class ID | Name | Threat Model | Distinguishing Features |
|----------|------|-------------|------------------------|
| 0 | Benign | - | Normal telemetry: low pkt_count, regular timing, CoAP POST to known port, normal NRSRP |
| 1 | Flood (DDoS/DoS) | T1 | Abnormally high window_pkt_count/window_byte_count for NB-IoT medium, high pkt rate |
| 2 | Botnet C2 | T2 | Unusual dst_port, periodic small packets (beaconing), abnormal coap_code patterns |
| 3 | DoS/Resource Exhaustion | T3 | High window_conn_attempts (RACH flooding), many retransmissions |
| 4 | Spoofing/Replay | T5 | Abnormal timing_advance (doesn't match satellite geometry), duplicate CoAP message IDs |
| 5 | Data Exfiltration | T4 | Abnormally large ip_payload_length, high uplink volume, unusual dst_port |

Note: T4 (Firmware Manipulation) is detected indirectly through exfiltration patterns. T5 (Adversarial Evasion) is out of scope (future work).

---

## NB-IoT NTN Protocol Stack Reference

```
Application:    CoAP (RFC 7252) / LwM2M / MQTT-SN
                  |
Transport:      UDP (RFC 768)
                  |
Network:        IPv6 (RFC 8200) or IPv4 (RFC 791)
                  |
PDCP:           TS 36.323 (ROHC compression, ciphering)
                  |
RLC:            TS 36.322 (AM mode, t-PollRetransmit extended to 6s for NTN)
                  |
MAC:            TS 36.321 (HARQ, TA MAC CE, k-Offset MAC CE)
                  |
PHY:            TS 36.211/212 (NB-IoT, 180 kHz, OFDMA DL / SC-FDMA UL)
                  |
Satellite:      LEO/MEO/GEO transparent or regenerative payload
```

### Key NB-IoT NTN Parameters

| Parameter | Value | Reference |
|-----------|-------|-----------|
| Bandwidth | 180 kHz (12 subcarriers x 15 kHz) | TS 36.211 |
| Transport Block Size | 15-317 bytes | TS 36.213, Table 16.5.1.2-1 |
| Max sustained UL throughput | ~22 kbps empirical, ~2-5 kbps practical NTN | PMC 7146203; arXiv 2406.14107 |
| Typical IoT payload | 1-50 bytes per message | Industry consensus |
| LEO RTT | ~4-8 ms one-way, ~40-120 ms RTT | TR 38.811 |
| GEO RTT | ~250-270 ms one-way, ~550-600 ms RTT | TR 38.811 |
| LEO pass duration | 300-450 seconds | PMC 9502177 |
| PSM T3412 max | 413 days | TS 24.301 |
| eDRX cycle max (NB-IoT) | 10,485.76 s (~175 min) | TS 36.331 |
| Max PDCP PDU | 1600 bytes | TS 36.323, Section 4.2.1 |
| Protocol overhead (MAC+RLC+PDCP+ROHC) | ~11 bytes | PMC 7146203 |
| CoAP minimum header | 4 bytes | RFC 7252 |
| NIDD: no IP/UDP overhead | saves 28-48 bytes | TS 23.682 |

### NIDD Path (alternative, no IP)

When using Non-IP Data Delivery (TS 23.682), the device does NOT see IP/UDP/CoAP headers. Only the raw user data container (TS 24.301, Section 9.9.4.24) plus NAS ESM wrapper fields are visible. Features 1-9 do not apply on NIDD path; features 11-20 still apply.

---

## Data Alignment Checklist

When generating synthetic traffic or validating the dataset, verify:

- [ ] All 20 features present in every sample
- [ ] `ip_payload_length` within NB-IoT TBS range (15-317 bytes typical, max 1600)
- [ ] `ip_next_header` is almost always 17 (UDP) for NB-IoT
- [ ] `udp_dst_port` is 5683 (CoAP) or 5684 (CoAPs) for benign traffic
- [ ] `coap_type` distribution: mostly NON (1) for telemetry, CON (0) for critical
- [ ] `coap_code` distribution: mostly POST (0.02) for sensor uplink
- [ ] `nrsrp` values in range 0-97 (index), mapping to -156 to -44 dBm
- [ ] `nrsrq` values in range 0-34 (index)
- [ ] `ce_level` is 0, 1, or 2 only
- [ ] `timing_advance` in range 0-1282
- [ ] `ta_common` reflects realistic satellite propagation delay
- [ ] `k_offset` in range 2-1023
- [ ] `window_pkt_count` for benign NB-IoT: very low (1-5 per window for normal telemetry)
- [ ] `window_byte_count` for benign: small (50-500 bytes per window)
- [ ] Attack classes have distinguishable feature patterns per the mapping above
- [ ] No traffic generated during satellite coverage gaps (pass-aware generation)
- [ ] Feature values match 3GPP specifications cited above
