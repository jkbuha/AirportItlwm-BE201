# Stage88: AP link parameters

Stage87 used CWmin15/CWmax1023/AIFSN2/TXOP0 in all four firmware AC records,
qos_flags3 with HT and2 without HT, and omitted protection from the link modify
mask. Linux mld copies the AP's EDCA settings, sets UPDATE_EDCA only for QoS,
sets TGN only for HT, and programs ERP/HT protection separately. The captured
VM2445088 WMM element specifies BE AIFS3, BK7, VI CW7–15/TXOP3008us and
VO CW3–7/TXOP1504us. This is a concrete configuration difference; it has not
been established as the cause of low throughput.

References: Intel/Linux `mld/link.c:iwl_mld_fill_qos_params`,
`iwl_mld_fill_protection_flags`, `mld/mld.h` FIFO mapping,
`fw/api/mac-cfg.h` link flags, and upstream Iwx MAC-context configuration.
https://github.com/torvalds/linux/blob/master/drivers/net/wireless/intel/iwlwifi/mld/link.c

The native driver now copies parsed net80211 AP parameters at association.
net80211 orders BE/BK/VI/VO; firmware orders BK/BE/VI/VO. Exponents are converted
to contention windows; TXOP units are converted to microseconds. Invalid
exponents, inverted windows, zero/out-of-range AIFS or overflowing TXOP fall
back to the previous conservative timing, expose source_valid=false and do
not prevent association. HT and ERP protection use LINK_CONFIG flag values,
not the older MAC_CONTEXT bit positions.

The gated watchdog compares current parsed parameters once per tick. Changed
profiles coalesce on the existing asynchronous transition worker. The update
modifies QoS/protection only (mask0x0c), preserves PHY/keys/BA/link timing and
records applied values only after a successful, current-generation firmware
reply. New AP generations or changed BSSIDs invalidate stale replies. A failed
command is not retried continuously with an identical profile. Initial and
subsequent full association requests program protection too (mask0x1e).

`phy-control linklegacy` requests the exact old contention/flags/protection
profile for a bounded comparison, only on a settled authorized HT20 link.
An independent 60second watchdog restores the AP profile; `linkap` restores
explicitly even while busy. Repeated requests do not extend the deadline.
Boot/association resets cancel the trial. Published requested/applied flags,
AIFS values, update/failure counters and firmware-result logs let the runner
verify that each comparison actually used the intended profile.

Host tests exercise the actual capture and wire builders against VM WMM values,
all HT protection modes, malformed bounds, and the actual gated poll/updater/
control methods with command-wait reentrancy, changed AP generations, changed
BSSIDs, failed-command latching, busy-state restoration and automatic expiry.
Stage87 remains the rollback candidate; no hardware performance claim is made
before these changes are tested on the 9350. HT20 remains the default.
