// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include "BE201NativeCommands.hpp"

// The HAL supplies a synchronous native command exchange: success means the
// firmware replied, not merely that a CPU mailbox accepted the key. The exchange
// must release the command gate while waiting and reject timeout/stale epochs.
class BE201AirportKeyAdapter {
public:
    using Exchange = int (*)(void *, uint8_t, uint8_t, const void *, unsigned);
private:
    void *owner = nullptr;
    Exchange exchange = nullptr;
    uint32_t stationMask = 0;
public:
    bool bind(void *context, Exchange callback, unsigned station) {
        if (owner || !context || !callback || station >= 32) return false;
        owner = context; exchange = callback; stationMask = uint32_t(1) << station;
        return true;
    }
    int install(const ieee80211_key *key) {
        if (!owner || !key) return ENXIO;
        if (key->k_cipher != IEEE80211_CIPHER_CCMP ||
            (key->k_flags & (IEEE80211_KEY_IGTK | IEEE80211_KEY_SWCRYPTO))) return EOPNOTSUPP;
        be201_mac::iwl_sec_key_cmd command;
        bool valid = be201_airport::ccmpKey(command, false, stationMask,
            key->k_id, key->k_flags & IEEE80211_KEY_GROUP, key->k_key,
            key->k_len, key->k_tsc, key->k_rsc[0]);
        int result = valid ? exchange(owner, 0x18, 5, &command, sizeof(command)) : EINVAL;
        be201_airport::wipe(&command, sizeof(command));
        return result;
    }
    int remove(const ieee80211_key *key) {
        if (!owner || !key) return ENXIO;
        if (key->k_cipher != IEEE80211_CIPHER_CCMP ||
            (key->k_flags & (IEEE80211_KEY_IGTK | IEEE80211_KEY_SWCRYPTO))) return EOPNOTSUPP;
        be201_mac::iwl_sec_key_cmd command;
        bool valid = be201_airport::ccmpKey(command, true, stationMask,
            key->k_id, key->k_flags & IEEE80211_KEY_GROUP, nullptr, 0, 0, 0);
        int result = valid ? exchange(owner, 0x18, 5, &command, sizeof(command)) : EINVAL;
        be201_airport::wipe(&command, sizeof(command));
        return result;
    }
    void unbind() { owner = nullptr; exchange = nullptr; stationMask = 0; }
};
