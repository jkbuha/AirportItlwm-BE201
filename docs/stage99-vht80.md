Stage99 adds opt-in native BE201 VHT20/40/80MHz, using the existing shared
net80211 VHT IE builder, peer capability/MCS intersection and association
negotiation. It does not modify the generic Intel driver or shared stack.

Public source defaults BE201VHT80Enabled to false. The private9350 test package
sets it true. The installed stage98 bundle is the immediate rollback target.
No CPU, ACPI, display, Bluetooth, firmware-start order, scan timing or key/replay
validation changes are included. A bounded hardware comparison is still needed;
no throughput improvement is claimed from host tests or a successful build.

The initial capability scope is5GHz, MCS0–7, at most two spatial streams and
80MHz, negotiated LDPC/short GI. There is no256QAM,160/80+80MHz, extended NSS,
beamforming/STBC/HE/EHT, or A-MSDU-in-A-MPDU capability. Existing receive BA and
software CCMP replay validation remain intact. TX aggregation stays disabled;
TLC's maximum MPDU remains2304 and TXOP limit zero.

Before AUTH, after any firmware restart, request the current MCC profile if
necessary. Verify NVM SKU11n/11ac/5GHz, hardware and current firmware channel
VALID/20/40/80 permission for all four constituent20MHz channels, and current
MCC response9's global REG_CAPA_V5_80MHZ_ALLOWED. Unknown/stale/invalid profiles
retain HT20. ACTIVE is a scan permission and is not required for joining an AP
as a client on a passive/DFS channel; active-probe policy remains unchanged.

The selected AP must supply valid VHT maps and a supported operation (USE_HT,
or80MHz with the matching primary80MHz center). Unsupported original160/80+80
encodings fall back before the VHT association request. A negotiated profile
is revalidated before firmware programming. A rejected profile, failed PHY
change or authorization command suppresses VHT for that peer for this driver
instance; subsequent association attempts use HT. No unsupported negotiated
width is silently represented as a20MHz firmware context.

PHY and acknowledged-width tracking, station MIMO/A-MPDU parameters,44byte
TLC_MNG_CONFIG API6 VHT mode/width/MCS masks and native v2/v3 rate decoding now
use the same copied negotiated profile. New registry counters distinguish VHT
20/40/80MHz,1/2SS, MCS0–7 and short/long GI. BE201PHYWidthMHz is firmware-ACKed;
BE201NegotiatedWidthMHz is the selected node profile. They must agree before
claiming successful wider operation. BE201VHTPeerEligible is eligibility, not
successful association or proof of throughput.

The existing phy-control width20 recovery command disables VHT for the current
boot and requests ordinary reassociation using HT20; no new root permission is
added. It does not change the persistent kext property. As with earlier width
changes, macOS may select another saved AP. Do not invoke it casually during a
comparison or retrieve credentials through an alternate path if Keychain denies
noninteractive access. Persistent rollback uses the versioned installer.

Tests cover actual shared IE construction, map/capability intersection and VHT
negotiation into native profiles/TLC; single-stream peers; WEP/TKIP/2GHz/disabled
fallback; all supported80MHz primary positions; incomplete NVM/MCC/global width
permissions; malformed maps/profiles; v2/v3 rates and rejected descriptor formats;
firmware-acknowledged width changes; authorization failures; and existing HT20/40,
key/replay, scan/regulatory, transition, receive/reorder and generic regressions.

Firmware definitions are compared against the pinned CachyOS/Linux source
09bc889a111715e4509b3819b628c9b9d9d09a0b: fw/api/rs.h, fw/api/nvm-reg.h,
iwl-nvm-parse.[ch], and native PHY control-position definitions. The existing
ItlIwx.cpp VHT negotiation/TLC logic supplies the compatibility reference; its
older firmware command layouts are not copied over the BE201 ABI.
