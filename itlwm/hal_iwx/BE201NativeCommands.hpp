// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#ifndef ETH_ALEN
#define ETH_ALEN 6
#endif
#include "be201_native/native_mac.hpp"
#include <string.h>

// Native firmware 106 SEC_KEY v1 and TX v10/11, from pinned Linux mld.
// All fields are written explicitly in little endian; no legacy BE200 commands.
namespace be201_airport {
inline void put(void *destination, uint64_t value, unsigned bytes) {
    auto out = static_cast<uint8_t *>(destination);
    for (unsigned i = 0; i < bytes; ++i) out[i] = uint8_t(value >> (i * 8));
}
inline unsigned get16(const uint8_t *p) { return unsigned(p[0]) | unsigned(p[1]) << 8; }
inline void wipe(void *destination, size_t bytes) {
    auto out = static_cast<volatile uint8_t *>(destination);
    while (bytes--) *out++ = 0;
}
inline bool ccmpKey(be201_mac::iwl_sec_key_cmd &command, bool remove,
                    uint32_t stationMask, unsigned keyID, bool group,
                    const uint8_t *key, size_t keyBytes, uint64_t txPN,
                    uint64_t rxPN) {
    memset(&command, 0, sizeof(command));
    if (!stationMask || keyID > 3 || (!group && keyID) ||
        txPN >> 48 || rxPN >> 48 || (!remove && (!key || keyBytes != 16))) return false;
    unsigned flags = 2 | (group ? 0x48 : 0); // CCMP, multicast and STA RX-only GTK.
    put(&command.action, remove ? 3 : 1, 4);
    if (remove) {
        put(&command.u.remove.sta_mask, stationMask, 4);
        put(&command.u.remove.key_id, keyID, 4);
        put(&command.u.remove.key_flags, flags, 4);
    } else {
        put(&command.u.add.sta_mask, stationMask, 4);
        put(&command.u.add.key_id, keyID, 4);
        put(&command.u.add.key_flags, flags, 4);
        memcpy(command.u.add.key, key, 16);
        put(&command.u.add.tx_seq, txPN, 8);
        put(&command.u.add.rx_seq, rxPN, 8);
    }
    return true;
}
struct TxLayout { unsigned headerBytes, commandBytes, bodyOffset, bodyBytes; };
// The input is an already encapsulated 802.11 frame from net80211, with no
// inserted CCMP IV for hardware encryption. Preserve its sequence/QoS fields.
// Non-aggregated STA mode only until aggregation/PMF negotiation is supported.
inline bool txCommand(uint8_t *out, size_t capacity, const uint8_t *frame,
                      size_t frameBytes, unsigned queue, unsigned slot,
                      bool hardwareKey, bool authorized, TxLayout &layout, bool highPriority=false) {
    layout = {};
    if (!out || !frame || frameBytes < 24 || frameBytes > 2304 ||
        queue == 0 || queue > 255 || slot > 127) return false;
    unsigned fc = get16(frame), type = fc & 12;
    if ((fc & 3) || (type != 0 && type != 8) ||
        (fc & 0x300) == 0x300 || (fc & 0x400) || (frame[22] & 15) ||
        (type == 0 && (fc & 0x8000))) return false;
    unsigned header = 24;
    if (type == 8 && (fc & 128)) {
        header += 2;
        if (fc & 0x8000) header += 4;
        if (frameBytes < header || (frame[24] & 0x80)) return false; // no A-MSDU
    }
    if (frameBytes < header || (type == 0 && (fc & 0x4000)) ||
        bool(fc & 0x4000) != hardwareKey) return false;
    unsigned paddedHeader = (header + 3) & ~3U;
    unsigned body = unsigned(frameBytes) - header;
    constexpr unsigned bodyOffset = 64; // proven stage44 separates command/header from payload
    unsigned total = bodyOffset + body;
    if (capacity < total) return false;
    memset(out, 0, total);
    out[0] = 0x1c; out[2] = uint8_t(slot); out[3] = uint8_t(queue);
    put(out + 4, frameBytes, 2);
    unsigned flags = hardwareKey ? 0 : 2;
    if (type == 0 || !authorized || highPriority) flags |= 4;
    put(out + 6, flags, 2);
    put(out + 8, (header / 2) << 8 | (paddedHeader != header ? 1 << 13 : 0), 4);
    memcpy(out + 32, frame, header);
    memcpy(out + bodyOffset, frame + header, body);
    layout = {header, 32 + paddedHeader, bodyOffset, body};
    return true;
}
static_assert(sizeof(be201_mac::iwl_sec_key_cmd) == 80, "native SEC_KEY v1");
}
