# Tahoe BE201 address bootstrap trial

Status: code `278f32a` passes association, DHCP, Wi-Fi-bound HTTPS traffic and
an unchanged-build reboot/autojoin on XPS9350 BE201 8086:a840/8086:40e0 with
Tahoe 25G332. The verified network currently uses a fixed private address.
Other address modes, networks, roaming and sleep are not yet validated.
The sections below retain the evidence and sequence of earlier trials.

The captured Tahoe 25G332 association requests fail before WCL submits a join:
valid private addresses receive Unsupported from the BE201 guard, whereas
factory-address requests arrive at IO80211MacAddressAgent as six zero bytes and
receive BadArgument there. CoreWLAN can separately read the physical address.
The latter path remains an independent investigation; MAC validation is not
relaxed to accept zero. A temporary per-network factory-address control did not
restore association.

This candidate replaces the private-address rejection with a serialized restart:

1. Copy the six-byte request before entering the shared controller/HAL gate.
2. Reject invalid, overlapping and disabled-interface changes. Exact replays
   synchronize BSD state without restarting firmware or clearing an outer
   request's serialization state.
3. Stop the old firmware using the existing verified-stop/quarantine contract.
   Only then emit internal STOPPED, which aborts the old WCL scan without
   advertising a new adapter-availability transition.
4. Synchronize BSD and net80211 identity. Before starting the worker, take an
   immutable value snapshot. The initial boot with no known address still uses
   the factory registers.
5. Use the same selected address in MAC_CONFIG_CMD, LINK_CONFIG_CMD and the ready
   callback. Later factory-register reads must agree with the original physical
   identity. No DMA mapping, MMIO sequence or native command ownership changes.
6. Emit internal READY only after the actual latest SCAN transition succeeds,
   the dispatcher leaves its transitioning state, and firmware/interface state
   is ready. Existing WCL logic consumes the restart flag and resumes one
   deferred join. Stale generations, cancellation and failure cannot emit READY.

The HAL and WCL share `_fCommandGate`: AirportItlwm passes that exact gate to
`initWithController`, and WCL uses the same global gate. There is no newly
introduced cross-gate acquisition. Bootstrap commandSleep releases this gate;
reentrant changed-address requests therefore remain Busy until completion.
The worker snapshot is never changed while the prior worker runs or is
quarantined. Successful disable clears cancelled transition work so a stale
pending SCAN cannot suppress rearming the new boot's timer.

Native firmware marks failed command replies in the group byte. The existing
bootstrap accepts only exact expected opcode/group/sequence replies; the trial
does not guess the meaning of arbitrary response payload words. Linux's native
MLD code likewise supplies the interface address in `local_mld_addr` and the
link address in `local_link_addr`:

- https://github.com/torvalds/linux/blob/v6.18/drivers/net/wireless/intel/iwlwifi/mld/iface.c
- https://github.com/torvalds/linux/blob/v6.18/drivers/net/wireless/intel/iwlwifi/mld/link.c

Validation includes 4,224 immutable-address/native-wire cases, actual controller
method mocks for admission, stop/start/BSD errors and nested calls, 3,072 actual
completion-method cases, the existing reentrant transition tests, the full
ASan/UBSan host suite, and the AirportItlwm-Tahoe release build. The non-BE201
setter path and Sequoia setter behavior are retained and covered by mocks.

For recovery, preserve the verified kext, configuration and known-working
per-network policy. Keep an independent management connection available before
address-policy comparisons. Do not treat successful scanning or a version
property as proof of authentication, association, DHCP or stable traffic.

## Receive-side key completion (9350 follow-up)

The first physical Tahoe trial passed native address selection and reached two
WPA2 four-way exchanges: messages 1/3 arrived and 2/4 were transmitted, but
`BE201KeyInstalls` stayed zero. The HAL returned `EBUSY` from `setKey` while
`receiving` without retaining any work. Net80211 treats that return as a promise
of asynchronous completion and deliberately leaves the controlled port closed.

The HAL now copies at most five CCMP keys into gate-owned storage, excluding
`k_priv` and any node pointers. Its existing transition timer installs them after
receive processing. Each request is tied to its association generation and BSSID;
reset, teardown and matching deletion clear queued values. An in-flight deletion
invalidates the association, so the old firmware completion cannot open a port.
Replays preserve packet-number maxima in the live net80211 key and the existing
hardware reinstall guard. Copies are wiped on consumption or cancellation.

Link-up requires acknowledged key installation, the installed pairwise key,
firmware authorization and a still-current completed supplicant handshake. Key
failure leaves the port closed and requests a fresh scan. No synchronous firmware
wait is introduced inside receive processing. Scalar counters distinguish queued,
failed and pending operations; keys are never exported. The actual-method host
fixture exercises success, error, cancellation, deletion and replay paths under
ASan/UBSan. Hardware association, DHCP and traffic remain required validation.

## Transmit metadata diagnostic

The deferred-key build completed the physical four-way handshake and installed
PTK/GTK, with no pending keys or deferred errors. Broadcast traffic decrypted,
but data TX returned retry-limit failures and DHCP did not complete. A bounded
BPF capture showed the DHCP Ethernet source matches the selected BSD private
address; it did not use the controller's factory address.

`BE201TxAuditVersion=1` records only scalar comparisons for the first 64 data
frames after each firmware boot, immediately after encapsulation and existing
key validation. It checks transmitter address against net80211 and BSS identity,
receiver against the AP, installed-key identity, direction, protection and QoS.
It retains no frame, address or key, adds no reads of MMIO or kernel pointers,
and changes no admission, encapsulation, submission or completion decision.
`BE201TxAuditEpoch` identifies resets of this bounded ledger. These observations
are diagnostic, not a fix for the unresolved data-transmission fault.

## Fast handshake during the RUN transition

In diagnostic boot `5C946F86`, the AP's successful association was followed by
message 3 while net80211 still reported ASSOC: the driver's RUN task was waiting
for firmware commands. The previous queue admission required RUN/associated and
rejected that key, causing a new SCAN. `BE201KeyEarlyRunVersion=1` permits copying
the key only for an accepted AID, matching AP and an exact queued/current RUN
transition. The executing generation must match, and a newer transition, teardown
or different AP still rejects it. Actual key installation retains the existing
post-RUN checks; no firmware command or link-up is moved into receive processing.
Actual-method controls cover queued/executing RUN, wrong phase/AP/generation,
missing AID, transition failure and cancellation. This addresses the observed
handshake race; data-transmission failures still require separate verification.

## Separate native and Ethernet addresses

Boot `7264D5FB` completed association, installed PTK/GTK and authorized the port.
All 59 sampled protected data frames addressed the correct AP and used the
installed key, but none had a transmitter address matching `ic_myaddr`/BSS local
identity. A prior DHCP capture showed the Ethernet source matched BSD's private
address. Exact source audit found `if_setlladdr` writes only
`arpcom::ac_enaddr`; `ieee80211com::ic_myaddr` is separate. The MAC setter changed
the former, leaving the firmware boot snapshot and management/PTK identity at the
old address. This explains the split between management and ordinary data.

The Tahoe BE201 setter now synchronizes both gate-owned fields after a verified
old-worker stop and successful BSD address update, before enabling firmware. A
same-address replay repairs the Ethernet field without restarting firmware.
`BE201WCLMacBootstrapVersion=2` identifies this correction. Generic/legacy driver
paths remain unchanged. No transmit-header rewrite is used.

The actual-method fixture previously aliased these independent fields and hid
this defect. It now models separate `arpcom`/`ieee80211com` fields and extracts the
real `if_setlladdr` implementation from `_if_ether.h`. A mutation control that
removes the native-address write must fail. Runtime DHCP/traffic still determine
whether the corrected identity resolves connectivity.

## Physical validation, 2026-11-02

Code commit `278f32a` (kext UUID `17E2D0F5-70DE-3DF4-869C-59F172712B53`)
connected on the XPS9350 in boot `2A9A50D7`, using **Fixed private address**
(`static`) for VM2445088. The native default/factory request still passed an
all-zero address and was rejected before the driver callback; that path remains
unresolved. The per-network setting has a protected backup and a separate explicit
restore action. Other known networks were not changed.

The successful run obtained DHCP, installed PTK/GTK without deferred errors,
matched transmitter/native/BSS addresses in all 64 sampled data frames, and
reported zero TX failures. Tests explicitly bound to Wi-Fi en3 passed four
router pings with no loss, Apple's HTTPS connectivity page and a 1 MiB HTTPS
transfer (local source 192.168.0.189). The driver RX data counter exceeded 1 GB
in the running session. The old `networksetup -getairportnetwork` query still
reported unassociated despite the working native UI, DHCP and traffic.

The complete current OC folder was copied to an APFS recovery directory on the
9350 and all 655 files hash-verified. The kext and exact non-verbose configuration
were also preserved on the development machine. Existing recovery files were
retained. Reboot persistence subsequently passed as described below. Longer stability
and other address modes/networks remain separate tests.


## Reboot and native address-policy comparison

Boot `3253A6C9` loaded the same verified release and rejoined automatically,
without user input. Wi-Fi-bound router ping passed 4/4 with no loss, and both
Apple HTTPS and a 1 MiB transfer succeeded. All eight CPUs and the existing
USB/eGPU configuration were retained.

A bounded live comparison restored the original *unset* private-address setting,
restarted airportd and recorded its native address request. Unlike earlier
failures, the request was now nonzero, unicast and accepted. DHCP renewal
succeeded. However, the active address remained locally administered and differed
from the controller factory address. By the final restoration check, the profile
already contained `static` again. This is evidence that the original policy can
now rejoin using the cached private address; it does **not** prove that explicit
private-address Off or factory-address joining works. The comparison retained
all other network profiles and the tether configuration.

Exact 25G332 native-code audit also excludes two tempting speculative fixes:

- `IOSkywalkEthernetInterface::initRegistrationInfo` does not call the hardware
  address getter. Although that getter returns zero before MacAddressAgent exists,
  the registration method alone does not prove such an early call occurs. No
  startup reorder or zero-address substitution is justified by this evidence.
- The legacy `apple80211getSSID` wrapper dispatches None/SAP/AWDL protocol classes,
  not InfraProtocol. Its SAP/AWDL slot cannot be transplanted into the driver's
  InfraProtocol vtable. The unassociated `networksetup` result is consequently
  insufficient evidence of a misplaced driver getter. The native HW_ADDR wrapper
  does dispatch the existing Infra getter at slot `0xfe8`; its version/address
  layout matches the current implementation.

No additional kernel change was deployed for these comparisons.

## Sustained traffic and reconnection validation

The same `3253A6C9` boot passed three 64 MiB LAN downloads and three 16 MiB LAN
uploads, all explicitly bound to Wi-Fi en3. SHA-256 checks matched at the
receiver in both directions: 192 MiB down and 48 MiB up. Downloads measured
43–56 Mbps and uploads 24–34 Mbps on the observed 20 MHz, two-stream HT link.
The temporary LAN endpoints served only generated test data and closed after
the bounded tests. A larger Cloudflare download was separately rejected with
HTTP 403 and is not classified as a driver failure.

Three further radio-off/on reconnection cycles each restored DHCP, passed router
ping and HTTPS, and installed fresh association keys. Gateway probes throughout
the LAN and reconnection checks had no packet loss. Driver snapshots before and
after the tests recorded zero TX, deferred-key, RX-decryption, software-MIC,
block-ack, scan and firmware errors. The existing bounded transmitter ledger
continued to match all 64 sampled source addresses after each firmware restart.
The loaded UUID and the EFI binary/configuration hashes still matched the
preserved baseline. No additional kext or configuration edit was required.

This validates the tested network and address policy, not every feature of the
BE201. Explicit factory-address Off, other security modes/networks, roaming,
sleep/wake and wider-channel VHT/HE operation remain unverified. The existing
MAC power command deliberately uses CAM (flags zero); these results do not
validate RF power saving. A separate read-only four-hour registry observation
records later error counters without resetting the device or changing policy.
