// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include "BE201NativeCommands.hpp"

namespace be201_airport {
// A complete mapped slot lies within one IOVA page. The caller publishes the
// TFD count/doorbell only after copying this descriptor, command and byte count.
// No physical-address fallback, retained mbuf, or pointer into a recycled RBD.
inline bool txDescriptor(be201_native::iwl_tfh_tfd &descriptor, uint64_t address,
                          const TxLayout &layout) {
    memset(&descriptor, 0, sizeof(descriptor));
    if (layout.headerBytes != 24 && layout.headerBytes != 26 && layout.headerBytes != 30) return false;
    unsigned commandBytes = 32 + ((layout.headerBytes + 3) & ~3U);
    if (layout.commandBytes != commandBytes || layout.bodyOffset != 64 ||
        layout.bodyBytes > 2304 - layout.headerBytes) return false;
    unsigned span = layout.bodyOffset + layout.bodyBytes;
    if (address >= (1ULL << 36) || span > (1ULL << 36) - address ||
        (address & 4095) + span > 4096 || (address & 3)) return false;
    put(&descriptor.tbs[0].tb_len, 20, 2); put(&descriptor.tbs[0].addr, address, 8);
    put(&descriptor.tbs[1].tb_len, commandBytes - 20, 2); put(&descriptor.tbs[1].addr, address + 20, 8);
    if (layout.bodyBytes) {
        put(&descriptor.tbs[2].tb_len, layout.bodyBytes, 2);
        put(&descriptor.tbs[2].addr, address + layout.bodyOffset, 8);
    }
    put(&descriptor.num_tbs, layout.bodyBytes ? 3 : 2, 2);
    return true;
}

// Protect with the HAL lock. Frames are copied from net80211 once; firmware
// never sees this CPU queue. DMA slots remain separately owned until SSN reclaim.
class TxQueue {
public:
    static constexpr unsigned Capacity = 64, MaxFrameBytes = 2304;
    enum Result { Accepted, Full, Rejected };
    struct Frame { unsigned bytes; bool hardwareKey, authorized, highPriority;
        uint64_t epoch; uint8_t data[MaxFrameBytes]; };
private:
    Frame frames[Capacity]{};
    unsigned reader = 0, writer = 0, count = 0;
    uint64_t epoch = 1;
    bool accepting = false;
public:
    void start() { accepting = true; }
    Result submit(const uint8_t *data, unsigned bytes, bool hardwareKey, bool authorized, bool highPriority=false) {
        if (!accepting || !data || bytes < 24 || bytes > MaxFrameBytes) return Rejected;
        if (count == Capacity) return Full;
        Frame &frame = frames[writer];
        frame.bytes = bytes; frame.hardwareKey = hardwareKey; frame.authorized = authorized; frame.highPriority=highPriority;
        frame.epoch = epoch; memcpy(frame.data, data, bytes);
        writer = (writer + 1) % Capacity; ++count; return Accepted;
    }
    bool take(Frame &output) {
        if (!count) return false;
        output = frames[reader]; be201_airport::wipe(&frames[reader], sizeof(Frame));
        reader = (reader + 1) % Capacity; --count; return true;
    }
    // Called once the outgoing DMA pipeline is stopped or when disconnecting
    // cancels only queued CPU frames. Caller separately retains live DMA slots.
    void stop() {
        accepting = false; be201_airport::wipe(frames, sizeof(frames));
        reader = writer = count = 0; if (++epoch == 0) ++epoch;
    }
    unsigned queued() const { return count; }
    uint64_t currentEpoch() const { return epoch; }
};
}
