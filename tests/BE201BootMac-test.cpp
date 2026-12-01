#include "itlwm/hal_iwx/BE201BootMac.hpp"
#include "itlwm/hal_iwx/be201_native/be201_wire.hpp"
#include <cassert>
#include <cstdio>

static void checkWire(const uint8_t factory[6], const uint8_t *requested) {
    be201::BootMac choice;
    uint8_t mac[6] = {}, link[6] = {}, ready[6] = {};
    assert(choice.select(factory, requested));
    assert(choice.copyForFactory(factory, mac));
    assert(choice.copyForFactory(factory, link));
    assert(choice.copyForFactory(factory, ready));
    const uint8_t *expected = requested ? requested : factory;
    be201_mac::iwl_mac_config_cmd m, baselineM;
    be201_mac::iwl_link_config_cmd l, baselineL;
    be201::stationMac(m, mac); be201::stationMac(baselineM, factory);
    be201::stationLink(l, link); be201::stationLink(baselineL, factory);
    assert(!memcmp(m.local_mld_addr, expected, 6));
    assert(!memcmp(l.local_link_addr, expected, 6));
    assert(!memcmp(ready, expected, 6));
    // Address selection must not alter action, identity, filter, PHY or any
    // reserved/unsupported field in the already-qualified native payloads.
    memcpy(m.local_mld_addr, factory, 6);
    memcpy(l.local_link_addr, factory, 6);
    assert(!memcmp(&m, &baselineM, sizeof(m)));
    assert(!memcmp(&l, &baselineL, sizeof(l)));
}

int main() {
    const uint8_t factory[6] = {0x10,1,2,3,4,5}, zero[6] = {};
    uint8_t requested[6] = {2,9,8,7,6,5}, output[6];
    be201::BootMac unselected;
    memset(output, 0xa5, 6);
    assert(!unselected.copyForFactory(factory, output));
    for (auto b : output) assert(b == 0xa5);
    assert(!unselected.select(nullptr, requested));
    assert(!unselected.select(zero, requested));
    assert(!unselected.select(factory, zero));
    assert(!be201::BootMac::valid(nullptr));
    checkWire(factory, nullptr); checkWire(factory, factory);
    unsigned cases = 0;
    for (unsigned first = 0; first < 256; ++first) {
        requested[0] = uint8_t(first);
        assert(be201::BootMac::valid(requested) == !(first & 1));
        if (first & 1) {
            be201::BootMac invalid;
            assert(!invalid.select(factory, requested));
            continue;
        }
        checkWire(factory, requested);
        be201::BootMac immutable;
        assert(immutable.select(factory, requested));
        uint8_t snapshot[6]; memcpy(snapshot, requested, 6);
        assert(immutable.select(factory, requested)); // exact replay
        requested[5] ^= 0x80; // caller storage cannot mutate the snapshot
        assert(!immutable.select(factory, requested));
        assert(immutable.copyForFactory(factory, output));
        assert(!memcmp(output, snapshot, 6));
        uint8_t otherFactory[6]; memcpy(otherFactory, factory, 6);
        otherFactory[5] ^= 0x80;
        memset(output, 0xa5, 6);
        assert(!immutable.copyForFactory(otherFactory, output));
        assert(!immutable.select(otherFactory, snapshot));
        for (auto b : output) assert(b == 0xa5);
        assert(!immutable.copyForFactory(factory, nullptr));
        ++cases;
    }
    // Mixed locally/universally administered addresses, not only one seed.
    uint32_t random = 0x18c001;
    for (unsigned n = 0; n < 4096; ++n) {
        for (auto &b : requested) {
            random = random * 1664525U + 1013904223U;
            b = uint8_t(random >> 24);
        }
        requested[0] &= 0xfe; requested[5] |= 1;
        checkWire(factory, requested); ++cases;
    }
    printf("BE201 boot MAC: %u immutable/wire-consistency cases PASS\n", cases);
}
