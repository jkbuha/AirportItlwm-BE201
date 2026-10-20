# Stage90: flush firmware release-only receive batches

Firmware RX frame-release and BAR-release notifications (`0xc3` and `0xc2`)
call `State::receiveRelease`. That callback can release net80211 buffered MPDUs
into the shared RX batch. The engine previously marked its end-pass flush pending
only for an RX_MPDU notification (`0xc1`). A completion pass containing only
release notifications could therefore leave a batch below the32-frame threshold
queued until a later data notification or explicit batch-control flush.

Mark release notifications as receive work too. Flush once at the existing pass
boundary, retaining batching, packet ordering, command-gate ownership and all
normal RX safety checks. Empty, stale or rejected releases merely result in an
empty flush. No firmware format, replay check, NSSN algorithm, scan policy, PHY
width, queue size, timer, LDPC, CPU, display or Bluetooth change is included.

The regression compiles the actual engine dispatch and end-pass flush with the
actual RX batching and mbuf-list methods. It reproduces the missing release-only
flush on stage89, then covers both release opcodes/groups, zero/short/threshold
batches, mixed data/release ordering and unrelated/initialization exclusions.
The initial mixed-batch assertion was corrected: enqueueing a24-frame list onto
13 pending frames flushes all37 at once;32 is a trigger threshold, not a hard
maximum. This fixture correction does not change production batching.

This is a demonstrated software delivery bug, not yet a demonstrated cause of
all observed throughput variation. Hardware testing must establish whether actual
release-only traffic benefits. Preserve the stage89 baseline and compare bounded
traffic, scans, application pauses and association/replay/CCMP counters in one
boot. HT20 remains the default and existing HT40 trials remain bounded.

Linux reference: `drivers/net/wireless/intel/iwlwifi/mld/agg.c` releases buffered
frames on both notification types into its normal receive delivery path:
https://github.com/torvalds/linux/blob/master/drivers/net/wireless/intel/iwlwifi/mld/agg.c

A direct-HTTPS diagnostic on unchanged stage89 was attempted to separate shared
Wi-Fi server airtime from receive performance. Its16MiB requests received HTTP403
and aborted before any width change. These are endpoint/test failures, not Wi-Fi
transfer failures; they provide no20/40MHz performance comparison. A separate4MiB
curl request succeeded, but it is too short to establish sustained throughput.
