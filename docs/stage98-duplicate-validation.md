Stage98 tests a receive-path difference against the BE201 Linux mld driver.
Stage97's native path discarded a matched protected QoS MPDU whenever firmware
status bit22 (DUPLICATE) was set, before net80211 saw the frame. The completed
stage97 hardware test counted410 such drops, with no OLD_SN or unexpected A-MSDU
drops. This observation does not prove those frames were unique or that the
discard caused the observed TCP pauses.

Pinned Linux09bc889a111715e4509b3819b628c9b9d9d09a0b mld/rx.c,
iwl_mld_is_dup(), validates duplicate retransmissions using the header retry bit
and sequence/subframe state rather than that firmware status bit alone. The
existing regular AirportItlwm ItlIwx.cpp iwx_detect_duplicate() also validates
retry/sequence state. Older Linux mvm/rxmq.c does discard the firmware flag;
these are different receive implementations, so do not generalize this change
to other Intel hardware or the generic iwx path.

For the native BE201 matched-BA path only, stage98 admits firmware-flagged frames
to the existing net80211 validation. Existing BA window/buffer duplicate handling,
per-TID retry/sequence checks and CCMP replay validation remain unchanged. OLD_SN
and unsupported A-MSDU exclusions remain unchanged. No plaintext/decryption
validation, PN state, key handling or generic driver path is changed.

Telemetry BE201RXBAFirmwareDuplicateHints counts the status hints, and
BE201RXBAFirmwareHintPasses counts hints admitted to the stack. Neither counts
successful Ethernet delivery or proves recovered valid frames. Legacy native
BE201RXBADuplicateDrops remains zero; BE201RXDuplicate and BA/CCMP counters
describe actual stack rejection. A maximum of eight header-only hint logs records
retry, sequence, NSSN and admission, without payload or credentials.

Regression tests exercise the actual native predicate and actual net80211 retry
checks, including fresh hinted sequences, real retries without firmware hints,
TID separation and wrap. The actual BA reorder test adds duplicate buffered and
already-delivered frames, verifying they do not reach downstream replay checks.
All existing CCMP/key, reorder and generic-path tests remain required.

This is a controlled compatibility/performance comparison, not a claimed fix for
all pauses. HT20, LAR/MCC policy, scan timing and firmware initialization remain
the stage97 baseline. Stage97 is the immediate rollback target. Hardware results
must distinguish admitted hints from actual delivery and measure disconnects,
throughput, replays, duplicate/window losses and application pauses.

Reference implementation:
https://github.com/CachyOS/linux/tree/09bc889a111715e4509b3819b628c9b9d9d09a0b/drivers/net/wireless/intel/iwlwifi/mld
