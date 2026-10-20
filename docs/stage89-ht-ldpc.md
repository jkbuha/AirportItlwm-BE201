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

Preserve stage88 as the working rollback. After one candidate boot verify
LDPCAdvertised, LDPCNegotiated and TLCFlags2 on a supporting AP, then actual
RXHTLDPCFrames. Batch HT20/HT40/HT20 traffic and UDP comparisons in that same
boot; do not enable HT40 by default or claim a speed gain from negotiation alone.
