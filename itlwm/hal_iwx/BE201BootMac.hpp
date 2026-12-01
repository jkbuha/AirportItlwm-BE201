// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include <stdint.h>
#include <string.h>

namespace be201 {
// One immutable address choice for one firmware boot. No borrowed pointers.
// The MAC context, link context and ready callback must agree, including when
// a later factory-register read is used to validate the boot's identity.
class BootMac {
    uint8_t permanent_[6]{}, active_[6]{};
    bool selected_ = false;
public:
    static bool valid(const uint8_t *address) {
        if (!address || (address[0] & 1)) return false;
        unsigned bits = 0;
        for (unsigned i = 0; i < 6; ++i) bits |= address[i];
        return bits != 0;
    }
    bool select(const uint8_t *permanent, const uint8_t *requested) {
        if (!valid(permanent) || (requested && !valid(requested))) return false;
        const uint8_t *choice = requested ? requested : permanent;
        if (selected_)
            return !memcmp(permanent_, permanent, 6) && !memcmp(active_, choice, 6);
        memcpy(permanent_, permanent, 6);
        memcpy(active_, choice, 6);
        selected_ = true;
        return true;
    }
    bool copyForFactory(const uint8_t *permanent, uint8_t *out) const {
        if (!selected_ || !permanent || !out || memcmp(permanent_, permanent, 6))
            return false;
        memcpy(out, active_, 6);
        return true;
    }
};
}
