# Stage93: configure the mandatory MAC keep-alive in always-awake mode

Stage92 selected a real connected fragmented scan before test traffic as intended,
and validated408MiB with no AP or authentication failure. Nevertheless its first
scan-overlapped downloads still had318/404ms read pauses and TCP out-of-order
traffic. The timing change does not establish a fix for those symptoms.

Both Linux MLD and the retained vanilla Iwx backend send MAC_PM_POWER_TABLE even
when station power management is disabled. The firmware API explicitly requires
a keep-alive period regardless of power scheme/state, with minimum three DTIM
periods and a25second default. The native BE201 path sent device-wide power
configuration, but no per-MAC power profile. This is an independently documented
configuration omission; it is not a demonstrated cause of the scan-time losses.

The actual embedded firmware106 command-version TLV advertises opcode0xa9,
group1, commandAPI3. Startup now requires that API before using its20-byte wire
layout. After associated MAC/station configuration, authorization programs MAC0,
color0, flags0 and keep_alive_seconds=max(25,ceil(3*beacon_TU*DTIM*1024/1e6)).
Unknown DTIM0 uses the retained Iwx fallback1. Arithmetic is64bit and validated.
All PM, RF power-save, SMPS, low-power RX, DTIM skipping and uAPSD flags remain
zero. Device-wide power configuration and the existing always-awake behavior
remain unchanged. This does not implement sleep/wake or power saving.

Only a successful command completion for the same association generation/peer
records applied keep-alive telemetry. Authorization stops on a rejected/timed-out
profile command; a stale completion cannot mark a new AP configured. Telemetry
reports applied state, keep-alive seconds, constant CAM flags0, successful updates,
failures, stale completions and last command result. Repeated existing-key/rekey
handling remains unchanged. No scan/PHY/queue/reordering/crypto/CPU/panel/BT change
is added beyond the existing stage92 baseline.

Regression tests use the actual wire builder and actual configure/authorization
methods:20byte layout,zero PM flags,DTIM/interval limits,embeddedAPI3,command
ordering,early/final command failure,and association/peer/generation changes during
command wait. Unsupported firmware API is rejected before native device startup.
Hardware must verify the firmware accepts the profile,automatic connection and
key renewal remain stable,and scan-time traffic is measured without claiming a
throughput fix from profile acceptance alone. Preserve stage89 recovery and the
immediate stage92 rollback.

Primary references:
- Linux `mld/power.c`, `iwl_mld_power_build_cmd` / `iwl_mld_update_mac_power`:
  https://github.com/torvalds/linux/blob/master/drivers/net/wireless/intel/iwlwifi/mld/power.c
- Linux `fw/api/power.h`, `iwl_mac_power_cmd` CLIENT_PM_POWER_TABLE_S_VER_3:
  https://github.com/torvalds/linux/blob/master/drivers/net/wireless/intel/iwlwifi/fw/api/power.h
- Retained `ItlIwx::iwx_power_build_cmd` and `iwx_power_mac_update_mode`.
  Iwx normally sets RF power-save permission; this candidate deliberately uses
  Linux CAM flags0 to preserve the native backend's current radio behavior.
