# Stage94: enable adaptive dwell for connected scans

Stage93 completed 408 MiB without disconnects but did not resolve scan-time TCP pauses. It remains the immediate recovery version.

The pinned Linux MLD driver always adds `IWL_UMAC_SCAN_GEN_FLAGS_V2_ADAPTIVE_DWELL` (bit7) in `iwl_mld_scan_get_cmd_gen_flags`. Our v18 request already supplies the v11 general-parameter adaptive counts (2/8/10) and full-scan budget300, but its flags0x846/0x84e omitted this enable bit.

For ordinary associated scans only, stage94 enables bit7: flags0x8c6, or0x8ce when fragmented. Initial scans and explicit single-channel/long-dwell surveys retain their exact previous payload. Passive/DFS behavior, NVM channel coverage, 44/95/3 fragmented timing, scan cache/deferral/EBS handling, and MAC keep-alive remain unchanged. This allows firmware to use the existing adaptive dwell parameters; no reduction of pauses or throughput gain is claimed before hardware testing.

The actual-wire and actual scan-entry host tests check these masks and retained exclusions. Validate on hardware with the same idle-start normal scan and 408MiB traffic test, recording real scan completion, TCP gaps, disconnects and power-profile state. Both benchmark hosts use Wi-Fi, so absolute throughput comparisons have that limitation.

Primary implementation references: [Linux MLD scan](https://github.com/torvalds/linux/blob/master/drivers/net/wireless/intel/iwlwifi/mld/scan.c), [firmware scan ABI](https://github.com/torvalds/linux/blob/master/drivers/net/wireless/intel/iwlwifi/fw/api/scan.h). Audit uses the locally pinned7.2.9 copies, not an assumption that master is unchanged.
