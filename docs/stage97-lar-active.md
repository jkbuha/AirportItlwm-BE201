Stage97 corrects active-probe permission when firmware and NVM enable Location
Aware Regulatory (LAR). Stage96 required both static NVM and current MCC profiles
to carry ACTIVE. The saved BE201 NVM has LAR enabled and UNII1 profiles0xf61:
valid channels with static ACTIVE clear. This unnecessarily makes those channels
passive even if the current firmware MCC profile authorizes probing.

Pinned CachyOS/Linux09bc889a111715e4509b3819b628c9b9d9d09a0b,
iwl-nvm-parse.c, gates LAR on NVM regulatory.lar_enabled and firmware capability1.
Under LAR it does not apply the static channel regulatory restrictions; it derives
the runtime domain from MCC channels instead. Firmware106 capability TLV30 index0
contains0x9de7037e, including bit1. The captured BE201 NVM LAR field is1.

Stage97 parses the complete embedded firmware TLV stream, fails closed on malformed
capabilities, and enables this behavior only with capability1 plus the known NVM
LAR value1. Current validated MCC VALID+ACTIVE permission remains mandatory. The
existing NVM channel list, SKU/VALID checks and hardware/current RADAR exclusions
remain. Without both LAR gates, stage96's stricter intersection remains in effect.
There is no forced country, DFS probing, power override, channel expansion, PHY
capability change, or initial/survey scan change. Existing44/95/3 fragmented timing,
MCC invalidation/refresh guards, HT20 and MAC keep-alive remain.

New telemetry BE201RegulatoryLARSupported/LAREnabled and ActiveHighChannels makes
the actual firmware-authorized5GHz coverage visible. This is a correctness change;
no throughput or reliability benefit is claimed until actual hardware testing.

The same-boot stage97 UDP diagnostic is separate from the kext. Its sender stalled
on the wireless build peer and did not finish the intended packet train. Missing
unsent packets are not evidence of receive loss. Keep its partial result private;
the prior complete stage96 TCP test remains the relevant performance baseline.

References:
https://github.com/torvalds/linux/blob/master/drivers/net/wireless/intel/iwlwifi/iwl-nvm-parse.c
https://github.com/CachyOS/linux/tree/09bc889a111715e4509b3819b628c9b9d9d09a0b/drivers/net/wireless/intel/iwlwifi
