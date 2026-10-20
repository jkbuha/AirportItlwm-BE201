# Stage89: HT LDPC capability and observed RX PHY telemetry

Linux's `cfg/rf-fm.c` explicitly enables HT LDPC for the FM RF family used by
BE201. `iwl-nvm-utils.c:iwl_init_ht_hw_capab` advertises LDPC when that hardware
configuration supports it. The existing Iwx backend also advertises HT LDPC.
Our native backend omitted that capability, so net80211 filtered LDPC out of
AP capabilities and the firmware TLC configuration always had flags0.

References:
- https://github.com/torvalds/linux/blob/master/drivers/net/wireless/intel/iwlwifi/cfg/rf-fm.c
- https://github.com/torvalds/linux/blob/master/drivers/net/wireless/intel/iwlwifi/iwl-nvm-utils.c
- Linux `mld/tlc.c:iwl_mld_get_tlc_cmd_flags`, `fw/api/rs.h`.

This candidate advertises HT LDPC on the existing BE201-only backend. The real
net80211 capability parser intersects the AP and local capabilities; only that
intersection enables LDPC in the HT profile and TLC API6 flags bit1. Legacy and
non-LDPC peers keep flags0. HT20 remains the default; existing opt-in HT40 and
its fallback remain unchanged. No STBC, VHT, A-MSDU, RX reordering, queue limits,
scanning policy, firmware image, CPU, panel or Bluetooth changes are included.

New telemetry distinguishes advertised support, negotiated capability and the
last successfully acknowledged TLC flags. Per-current-AP protected HT descriptor
counts report LDPC/BCC, short/long GI and HT20/40 using actual RX rate_n_flags
v3. These counts are before duplicate/reorder filtering, not delivered IP packet
counts. They let a live test verify that the AP is actually sending LDPC frames
before attributing any performance change to this capability.

The host regression runs the actual net80211 HT advertisement and capability
intersection through the actual native TLC builder for every own/peer LDPC
combination and HT20/40. It checks unsupported-peer and legacy exclusions and
all observed width/GI/coding combinations in the RX decoder.

The pre-change stage88 UDP investigation found that the first quiet HT20 pass
could receive paced72Mbps without loss, while later HT40 and returned-HT20
samples had intermittent missing datagrams without reordering. Sender errors
and CCMP/replay/link-command errors were zero. System-wide UDP receive-buffer
drop counters also changed, so these measurements do not locate all loss on the
radio or prove a driver reordering bug. Both peers use Wi-Fi. LDPC is a verified
missing supported capability; a performance improvement remains unproven.

The wider-AP SBB channel-layout fields were audited and left unchanged: current
Linux mac80211 only populates the additional AP definition for EHT/OFDMA wider
bandwidth operation, not our HT connection. AMPDU density4us and64KiB factor,
MCS/SGI masks and HT40 control-channel position already match the HT Linux path.

Preserve stage88 as the rollback. HT40 remains opt-in; capability negotiation
alone does not establish a speed improvement.


## Hardware baseline: 20 October 2026

Validated on the XPS9350 with Ventura 13.7.8, VM2445088 channel108 and RSSI
approximately -56 to -59 dBm. TLC acknowledged flags2 and received protected
HT descriptors used LDPC at both widths. The stress test counted 280574 LDPC
and zero BCC descriptors; these are descriptor counts before duplicate filtering.

All 528 MiB of synthetic TCP traffic passed byte validation in one boot:

| Test | Download Mbps | Upload Mbps |
| --- | --- | --- |
| HT20 before width trial | 57.82, 63.34 | — |
| HT40 trial | 80.79, 73.34 | — |
| HT20 immediately restored | 22.68, 34.71 | — |
| HT20 settled | 50.38, 65.75 | — |
| HT20 stress, 12 downloads / 3 uploads | median56.99, range52.22–60.91 | median57.59, range46.97–62.51 |

The width comparison validated 120 MiB including warm-up; stress validated
408 MiB with three normal scan requests. No AP disconnects, local deauths or
disassociations, EAPOL failures, link-command failures, TX failures, CCMP replay
or decrypt errors occurred. The final state was authorized HT20, AP link policy,
no active trial, scanning idle and LDPC negotiated.

Receive stalls/reordering remain unresolved. Stress observed 2923880 TCP
out-of-order bytes, concentrated in two flows. BA lost-slot telemetry increased
by74 during the first flow overlapping a scan; that counter does not establish
physical radio loss or a driver reordering defect. Two real EBS scan results
were logged, status3 then0, without fallback; the second completed after the
stress snapshot. Both test endpoints used Wi-Fi, sharing airtime. HT20 throughput
was similar to stage88, so this baseline makes no demonstrated speed-gain claim
and does not enable HT40 by default. This is a tested baseline, not a long soak.

Private raw evidence is retained outside Git:
`stage89-live-evidence-20261020.tar.gz`, SHA256
`1872190fcadeb025918c65ff6bd1f4e97a115bec762255740076527a6fdcf91d`.
Release binary SHA256:
`ef1c0da5ca47390d77a7c1b86e3b986e3f259144dc044012b2bf4e10b6e67f0a`.
The source implementation is commit `3b7b54d`; this document records its hardware
validation. CPU, panel, Bluetooth and other OpenCore settings were unchanged.
