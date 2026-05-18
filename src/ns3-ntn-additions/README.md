# ns-3 NB-IoT NTN Additions

These files extend [ns3-lena-nb](https://github.com/tudo-cni/ns3-lena-nb) (TU Dortmund)
with NTN (Non-Terrestrial Networks) support for LEO satellite NB-IoT simulation.

## Integration into ns3-lena-nb

1. Fork https://github.com/tudo-cni/ns3-lena-nb
2. Copy `model/*` files into the fork's `model/` directory
3. Copy `helper/*` files into the fork's `helper/` directory
4. Copy `examples/*` files into the fork's `examples/` directory
5. Add new source files to `wscript`:

```python
# In the module() section, add to obj.source:
    'model/leo-satellite-mobility-model.cc',
    'model/ntn-propagation-delay-model.cc',
    'model/ntn-free-space-loss-model.cc',
    'model/ntn-doppler-model.cc',
    'model/nbiot-telemetry-app.cc',
    'model/flood-attack-app.cc',
    'model/c2-beacon-app.cc',
    'model/rach-flood-app.cc',
    'model/spoofing-app.cc',
    'model/exfiltration-app.cc',
    'model/ids-feature-tracer.cc',

# Add to headers.source:
    'model/leo-satellite-mobility-model.h',
    'model/ntn-propagation-delay-model.h',
    'model/ntn-free-space-loss-model.h',
    'model/ntn-doppler-model.h',
    'model/nbiot-telemetry-app.h',
    'model/flood-attack-app.h',
    'model/c2-beacon-app.h',
    'model/rach-flood-app.h',
    'model/spoofing-app.h',
    'model/exfiltration-app.h',
    'model/ids-feature-tracer.h',
```

6. Modify existing ns3-lena-nb files for NTN timer adaptations:
   - `nb-iot-rrc-sap.h` — add SIB31-NB, SIB32-NB, ta_common, k_offset structs
   - `lte-enb-rrc.cc` — broadcast SIB31/32, extended NTN timers
   - `lte-ue-rrc.cc` — parse SIB31, TA pre-compensation
   - `lte-enb-mac.cc` — extended RAR window, HARQ for NTN RTT
   - `nb-iot-scheduler.cc` — k-offset scheduling compensation

## Files

### NTN Infrastructure (model/)
- `leo-satellite-mobility-model.{h,cc}` — circular orbit LEO satellite position/velocity
- `ntn-propagation-delay-model.{h,cc}` — distance-based satellite propagation delay
- `ntn-free-space-loss-model.{h,cc}` — FSPL + atmospheric attenuation
- `ntn-doppler-model.{h,cc}` — LEO Doppler frequency shift

### Traffic Applications (model/)
- `nbiot-telemetry-app.{h,cc}` — benign CoAP POST telemetry (label=0)
- `flood-attack-app.{h,cc}` — UDP flood to random ports (label=1)
- `c2-beacon-app.{h,cc}` — C2 beaconing to unusual port (label=2)
- `rach-flood-app.{h,cc}` — RACH connection flooding (label=3)
- `spoofing-app.{h,cc}` — replay with stale CoAP MsgID (label=4)
- `exfiltration-app.{h,cc}` — large payload exfiltration (label=5)

### IDS Feature Extraction (model/)
- `ids-feature-tracer.{h,cc}` — hooks into IPv6 TX/RX, logs 20 features + label to CSV

### Helper + Scenario
- `helper/ntn-helper.{h,cc}` — scenario setup helper
- `examples/nb-iot-ntn-ids-scenario.cc` — 20-UE, 7-day IDS dataset generation scenario

## Output

The IDS tracer produces a CSV with columns matching `docs/dataset_readme.md`:
```
ip_payload_length,ip_next_header,ip_hop_limit,udp_src_port,udp_dst_port,
udp_length,coap_type,coap_code,coap_tkl,direction,nrsrp,nrsrq,ce_level,
timing_advance,tx_power,ta_common,k_offset,window_pkt_count,
window_byte_count,window_conn_attempts,label
```

Import into the IDS training pipeline with:
```bash
python train/import_ns3_dataset.py dataset.csv
```
