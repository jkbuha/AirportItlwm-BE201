Stage99 adds opt-in native BE201 VHT20/40/80MHz, using the existing shared
net80211 VHT IE builder, peer capability/MCS intersection and association
negotiation. It does not modify the generic Intel driver or shared stack.

Public source defaults BE201VHT80Enabled to false. The private9350 test package
sets it true. The installed stage98 bundle is the immediate rollback target.
No CPU, ACPI, display, Bluetooth, firmware-start order, scan timing or key/replay
validation changes are included. Host tests, the Ventura build and the bounded
hardware validation below passed. Longer normal-use testing remains necessary.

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

## Hardware validation — 21 October 2026

Tested source: `449bb1f`, Dell XPS 9350 / BE201, macOS Ventura 13.7.8.
The device negotiated 80 MHz on channel 108; firmware acknowledged width 80
and primary-control position 4. Protected receive descriptors confirmed actual
VHT80 traffic, including two spatial streams. This is more than capability
advertisement or an eligibility flag.

The same boot completed **664 MiB** of verified traffic: eight 32 MiB direct
HTTPS range downloads, twelve 32 MiB LAN downloads and three 8 MiB LAN uploads.
An ordinary connected fragmented scan completed during the LAN test. All eight
Internet payloads had identical SHA-256 hashes and the requested size; the LAN
peer verified every synthetic payload.

| Measurement | Result |
| --- | --- |
| Direct download median | 256.11 Mbit/s (32.01 MB/s) |
| Direct download range | 176.22–280.42 Mbit/s (22.03–35.05 MB/s) |
| LAN download median | 138.18 Mbit/s |
| LAN upload median | 124.06 Mbit/s |
| AP/local disconnects, EAPOL or TX failures | No increments |
| CCMP replay/decryption errors | No increments |
| BA-window frame-lost, pre-advance or release counters | No increments |

The LAN receive sample contained 279,686 VHT80/2SS frames. Its 234 firmware
duplicate hints and 234 below-window rejections are consistent with ordinary
duplicate rejection; aggregate counts do not establish per-frame correlation
or recovery of unique payloads.

This was not an RF-identical A/B comparison. Stage98 direct downloads measured
76–83 Mbit/s, while stage97 had reached approximately 100 Mbit/s with different
modulation conditions. Stage98 LAN download median was 65.55 Mbit/s. Both LAN
endpoints use Wi-Fi: remaining LAN read pauses reached 313 ms and cannot be
attributed to BE201 alone. Direct downloads had a maximum mid-transfer read gap
of 74.38 ms, excluding connection/TLS setup. No scan overlapped those direct
flows. Throughput still varied, and this bounded run does not establish
long-term roaming, rekey, sleep/wake or overnight reliability.

The Ventura build retained the same 735 kernel imports, with none added or
removed. The complete host suite passed with AddressSanitizer and
UndefinedBehaviorSanitizer, including actual shared-stack VHT negotiation,
native PHY/TLC encoding, regulatory gates and existing HT/crypto regressions.
Stage98 remains the immediate rollback target. Full OC backup verification
confirmed that the update preserved the non-Wi-Fi configuration manifest.

The deployment kext is separate from the public default-off profile:

- Binary SHA-256: `a0a2a29718ecf9aadb2644133954793d6078fdf9c040e45fe89901b3132bdd61`.
- Private evidence archive SHA-256: `4d81f439810f705cb6b36d1ef6fb489a6f79c00d475d49c5f465553f870dd506`.

Raw captures, network identifiers, machine-specific installation records and
private deployment archives remain outside the public source repository.
