# Validation and remaining work

Public baseline: stage77, imported from development commit
`5c95e51`. The import changes documentation and build packaging, not driver logic.

A bounded runtime HT20 + QoS + RX-aggregation comparison completed fourteen
8 MiB LAN downloads over about seven minutes: 48.6–69.8 Mbit/s, median about
58 Mbit/s. No new access-point or local disconnect, TX, decryption or RX-BA errors
were observed during that comparison. The first transfer reported about 1.5 MiB
out of order while aggregation started; the following thirteen reported none.

After installing stage77, three 4 MiB transfers measured 40.60, 55.40 and
53.92 Mbit/s; a 16 MiB transfer measured 53.88 Mbit/s. The PHY reported
144 Mbit/s, MCS15, two spatial streams. These are application-level LAN results
between two wireless machines, not a wired-reference throughput guarantee.
Early association with a different access point occurred on that boot; the
subsequent measured target association had no additional disconnects.

Host tests exercise the actual frame, association, scan-cache, TX and RX helpers
with AddressSanitizer and UndefinedBehaviorSanitizer. They cannot establish
hardware stability. The primary remaining work is receive throughput, cold
aggregation startup and longer roaming/reliability testing.
