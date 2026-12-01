# Stage79 candidate: bounded 5 GHz HT40 trial

This candidate boots with the stage78 HT20 defaults. It adds runtime width20/width40 controls; it does not enable HT40 automatically.

Widening requires valid NVM 20/40 MHz permission for both channels, the Linux 5 GHz pairing direction, matching peer HT capability/operation, and net80211 negotiation of 40 MHz. A 2.4 GHz selection cancels the wider capability before association. Firmware PHY width/control is updated after negotiation, before the associated link/data queue is enabled. Firmware errors leave the last acknowledged PHY telemetry unchanged and stop association. TLC width, SGI masks and receive-rate decoding use the negotiated width.

The existing 60-second HT trial watchdog reverts an unconfirmed trial to legacy20. Confirm only after checking actual PHY width, association and data transfer. The external experiment must restore width20 and HT after the bounded trial. The stage77 recovery baseline remains unchanged; this candidate has not been hardware validated.

Host tests cover both NVM channel permissions, peer operation mismatch, width/control/SGI wire values, failed PHY command retries, narrowing and rate decoding. Existing HT20/legacy/reorder/replay/transition tests remain required.
