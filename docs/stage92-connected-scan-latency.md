# Stage92: protect connected traffic that starts after scan selection

Stage91 was a paired-capture diagnostic on the existing stage90 binary, not a
kernel release. All408MiB of synthetic TCP traffic completed with no AP drop.
Both Ethernet captures reported zero kernel capture drops. Their128-byte snapshots
retain TCP headers/options while intentionally omitting payload tails; the client
separately validates every synthetic payload byte. Sender/receiver sequence range
matching accounts for possible segmentation offload.

Two download flows had large receive-order holes, lasting approximately405.6ms
and400.7ms. In both, the original segment was visible in the sender capture but
absent from the receiver capture. The later received copy's TCP timestamp matched
the sender's retransmission rather than its original send. Matched outbound ACKs
also took roughly230–300ms between interface captures after accounting for the
clock-offset interval measured from matching SYN/SYN-ACK observations. These
captures locate the delay between endpoint interfaces, not a particular radio,
firmware queue, AP or on-air transmission. Zero software receive-window loss,
gap-timeout, below-window, pre-advance and release counters do not establish
wireless packet delivery.

Both large holes overlapped the one real background scan. The scan started about
26ms before the first download. Its selection saw an idle connection, so stage90
used120ms max-out/120ms suspend with no fragments. That selection remained in
force when bulk traffic began, despite later samples being busy. The preceding
traffic sampler cannot predict a download that starts immediately afterward.

Stage92 uses the existing fragmented scan payload for every authorized RUN
connection outside an explicit diagnostic survey:44ms max-out,95ms suspend and
three fragments. Linux MLD uses this profile for high traffic or global low
latency. This adapter chooses that low-latency profile for a connected link even
when its recent sample is idle. Initial/unassociated scans and explicit surveys
retain their prior payloads. EBS capability gates/failure fallback, cache reuse,
traffic deferral, dwell, channel coverage and AP selection remain unchanged.

The actual startScan regression reproduces the idle-before-traffic case on the
prior source and verifies the shorter payload after the change. It also checks
idle expiry, busy traffic, initialization/authorization exclusions, diagnostic
surveys, duplicate in-flight requests and cleanup failures. The actual EBS test
checks the corresponding fragmented cache flags. No timer/window/replay changes,
HT40 default, VHT advertisement or speculative PHY fields are added.

A fragmented sweep can take longer overall because it returns to the associated
channel more often. Hardware validation must measure completion, visible APs,
traffic pauses, loss/retransmissions and stable association; no improvement is
claimed from the timing constants alone. Existing stage89 and immediate stage90
rollbacks are preserved. The stage90 runtime-label correction is included.

Primary reference: Linux `drivers/net/wireless/intel/iwlwifi/mld/scan.c`,
`iwl_mld_get_scan_type` and the fragmented timing table:
https://github.com/torvalds/linux/blob/master/drivers/net/wireless/intel/iwlwifi/mld/scan.c

Private evidence remains outside Git:
- client capture archive SHA256 `c8c75eda89f270216e52d8f4dbdf3afa4665699ff0ca82480ad77b115d9cebff`
- peer capture archive SHA256 `193a3d47060a5b7c95bb3a3922c94501ffd0ccb12b8ae90c59a51d7b9a469a5e`
