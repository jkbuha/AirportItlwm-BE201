# Stage86: fragmented passive scans during traffic

Stage85 hardware testing verified traffic-aware scan deferral but two full scans still reduced 64MiB transfer rates to 47Mbps and produced substantial TCP out-of-order delivery. This candidate retains the stage85 deferral policy and changes only associated, authorized, non-survey scans while its recent traffic sampler reports load.

The local pinned Linux 7.2.9 `mld/scan.c` selects FRAGMENTED for high traffic or low-latency operation, with max_out_time=44, suspend_time=95, fragmented flag BIT(3), and num_of_fragments=3. The firmware general-params v11 structure already present in our scan request v18 contains these fields. Passive dwell remains110, all NVM channels, passive/DFS policy, receive chains, link selection and initial/idle scan payloads remain as before. Long/single-channel diagnostic surveys are deliberately excluded.

Linux reference source (local cached primary source, no assumption that this is latest upstream):
- mld/scan.c SHA256 575d02589f01469a13da14a9e31f977a06ae49073fc568a089487f8f8ac13824
- fw/api/scan.h SHA256 356c7196d4a51aceb2856d72ae3b6a6bd1e22e7a2a68a2ef74cf838f1a496d1b

Host tests execute the actual native startScan method against the real wire builder, checking busy selection, idle expiry, initial association and survey exclusions, duplicate requests, command error cleanup and balanced allocations. Wire tests verify that only the documented flag/timing/fragment fields differ. Existing regression suite is also required.

No HT40/VHT/HE change. HT20 remains the default. This candidate requires hardware validation: compare full-scan throughput, out-of-order traffic, scan duration and AP/firmware error counters. More fragments may lengthen total scan time, so a longer sweep is not by itself a failure. Do not promote as universally stable from one run.

HT40 investigation: local Linux PHY programming agrees with our control-position direction and secondary ctrl XOR4. Linux also programs AP sub-band bandwidth/position when available; ours leaves these zero. Before changing that, establish the device firmware PHY API version and AP-wide versus negotiated width semantics. No speculative sub-band fields are added here.
