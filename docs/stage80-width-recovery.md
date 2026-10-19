# Stage80 candidate: preserve the peer during an opt-in width trial

Stage79's hardware trial completed two HT20 downloads at 47.88/52.80 Mbps, but scanning selected the same SSID's 2.4 GHz BSSID. Its AUTH guard correctly cancelled HT40. A subsequent width20 request returned early and left the old trial deadline armed; the watchdog later disabled HT. HT20 was restored and explicitly confirmed without rebooting.

Stage80 clears the deadline even if AUTH has already narrowed the mode. An HT40 trial temporarily selects the currently associated, authorized 5 GHz BSSID, subject to that channel's NVM permissions. It preserves any existing explicit peer selection. Narrowing, timeout and radio disable release the temporary selection; a later user AP choice is preserved. Selecting a different peer cancels the trial rather than applying its experimental width to another AP.

Boot defaults remain HT20. Host tests cover automatic narrowing followed by width20, busy watchdog retry, both channel permissions, peer save/restore ownership, invalid and conflicting peer selections, actual PHY acknowledgements and existing HT20 behavior. This candidate still requires hardware validation; no HT40 throughput improvement has been demonstrated.
