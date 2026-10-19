# Stage78 receive-window candidate

Development candidate, not yet hardware validated. The recovery baseline remains
stage77. Firmware, channel width (HT20), rate capabilities, RXBA/QoS defaults,
interrupt setup and ordinary idle/initialization timing are unchanged.

## Receive admission ordering

The stage77 adapter submits the current MPDU to net80211 before applying the
firmware NSSN. If the hardware has jumped more than two receive windows ahead,
net80211 can discard that valid MPDU as implausibly far ahead. Applying NSSN
later cannot recover it. This creates a missing TCP segment even when firmware
reported no TX/RXBA command errors.

Stage78 pre-advances only an agreed current-peer/TID BA session, only for an
out-of-window forward sequence and forward firmware NSSN. The pre-advance stops
at the earlier of the current sequence and NSSN, never beyond the current frame.
It then admits the frame normally and applies the final NSSN. net80211 retains
its reorder buffer, metadata, duplicate handling and CCMP replay checks.
Old/duplicate/unsupported A-MSDU descriptors keep their existing drop behavior.

Reference: Linux/Intel and upstream Iwx receive reordering handle firmware window
advancement before current-frame storage/admission. The exact integration here
adapts that ordering to net80211's existing receive buffer, rather than adding a
second reorder or replay implementation. See upstream Linux iwlwifi mvm/rxmq.c
and this repository's ItlIwx::iwx_rx_reorder.

The production-function regression reproduces the previous current-frame loss
across window sizes 1/4/16/64 and wrapped sequence numbers. It verifies the
pre-admission correction, stale-NSSN rejection and preserved PN replay checks.
Hardware counters are needed to establish whether this explains observed losses.

## Bounded receive catch-up

The transport previously slept one millisecond between all completion batches,
even with known queued completions left after the 256-entry batch limit. Stage78
can process four further backlogged passes before a mandatory scheduler sleep.
Initialization and idle passes always retain the original sleep. This is queued
work processing, not busy-wait polling or a change to interrupt/DMA ownership.

New registry counters expose pre-advances, below/above-window discards, missing
BA buffer, window jumps, lost sequence slots, CCMP replay and decryption errors.
These distinguish ordinary discarded retransmissions from actual stack loss.

## Live stage77 comparison before this patch

Eight bounded profiles completed without a new AP disconnect: default socket,
1 MiB receive buffer, two parallel streams, repeated default, RX batches 1/32,
and TX windows 4/32. Aggregate throughput ranged about 21–39 Mbit/s in this run;
no profile showed a reproducible improvement. Nearly all measured protected
receive frames used MCS15. Several default-socket transfers recorded roughly
4 MiB TCP out-of-order bytes. Do not interpret near-zero firmware errors as
proof of in-order TCP delivery. Both endpoints use Wi-Fi, so rates are not a
wired-reference benchmark. Original runtime settings were restored and checked.
