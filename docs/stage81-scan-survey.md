# Stage81 candidate: passive scan and receive survey

The independent Linux scan sees the target 5GHz BSSID, whereas stage80's completed scans do not publish it. Linux beacon/probe-response dumps show the same advertised SSID, 100-TU interval and HT40 capabilities, so hidden SSID and slow beacon cadence do not explain the failure. A radio restart did not restore discovery.

This candidate adds opt-in passive surveys: full-band scanning, a selected NVM-valid channel, or a 220ms dwell on that channel. Default scanning remains byte-identical to stage80 (110ms dwell, connected 120ms off-channel/120ms home). A longer connected survey allows 240ms off-channel with the same 120ms home interval. No active probing, transmit-power or regulatory changes occur.

For 30 seconds, the survey records per-channel raw/parsed/beacon counts and up to four management-frame RX records (each capped at 4096 bytes). Histograms distinguish receive failures from adapter rejection. Existing stack bad-channel, channel-mismatch, short-element and management-discard counters are also published. Samples contain passive network metadata and should remain private.

The control schedules through the normal cache-scan entry, bypassing cache reuse only while a survey is enabled. Busy/unauthorized/unassociated or HT40 trial states reject starting a survey. Stop, radio disable and the 30-second watchdog restore normal scanning. User-space automation must also stop the survey in finally. This is a diagnostic candidate; no discovery or throughput fix has yet been demonstrated.
