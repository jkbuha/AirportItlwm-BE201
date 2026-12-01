#include "itlwm/hal_iwx/BE201NativeCommands.hpp"
#include <cassert>
#include <cstdio>
using namespace be201_airport;
int main() {
    unsigned checks = 0;
    uint8_t key[16]; for (unsigned i = 0; i < 16; ++i) key[i] = uint8_t(i + 1);
    be201_mac::iwl_sec_key_cmd command;
    assert(ccmpKey(command, false, 2, 0, false, key, 16, 0x123456789abc, 42));
    assert(command.action == 1 && command.u.add.sta_mask == 2 && command.u.add.key_flags == 2);
    assert(command.u.add.tx_seq == 0x123456789abc && command.u.add.rx_seq == 42);
    assert(!memcmp(command.u.add.key, key, 16)); checks += 4;
    for (unsigned id = 0; id < 4; ++id) {
        assert(ccmpKey(command, false, 2, id, true, key, 16, 0, 99));
        assert(command.u.add.key_flags == 0x4a && command.u.add.key_id == id);
        assert(ccmpKey(command, true, 2, id, true, nullptr, 0, 0, 0));
        assert(command.action == 3 && command.u.remove.key_flags == 0x4a);
        for (unsigned i = 20; i < sizeof(command); ++i) assert(reinterpret_cast<uint8_t *>(&command)[i] == 0);
        checks += 64;
    }
    assert(!ccmpKey(command, false, 0, 0, false, key, 16, 0, 0));
    assert(!ccmpKey(command, false, 2, 1, false, key, 16, 0, 0));
    assert(!ccmpKey(command, false, 2, 4, true, key, 16, 0, 0));
    assert(!ccmpKey(command, false, 2, 0, false, key, 15, 0, 0));
    assert(!ccmpKey(command, false, 2, 0, false, key, 16, 1ULL << 48, 0)); checks += 5;
    uint8_t frame[2304] = {}, out[2368]; TxLayout layout;
    for (unsigned fc = 0; fc < 65536; ++fc) {
        frame[0] = uint8_t(fc); frame[1] = uint8_t(fc >> 8); frame[24] = 5;
        memset(out, 0xa5, sizeof(out));
        bool result = txCommand(out, sizeof(out), frame, sizeof(frame), 7, 127, fc & 0x4000, true, layout);
        if (result) {
            unsigned type = fc & 12;
            assert((fc & 3) == 0 && (type == 0 || type == 8) && (fc & 0x300) != 0x300);
            assert(out[0] == 0x1c && out[2] == 127 && out[3] == 7);
            assert(get16(out + 4) == sizeof(frame));
            assert(!memcmp(out + 32, frame, layout.headerBytes));
            assert(!memcmp(out + layout.bodyOffset, frame + layout.headerBytes, layout.bodyBytes));
            for (unsigned n = 32 + layout.headerBytes; n < layout.bodyOffset; ++n) assert(out[n] == 0);
            unsigned used = layout.bodyOffset + layout.bodyBytes;
            for (unsigned n = used; n < sizeof(out); ++n) assert(out[n] == 0xa5);
        } else { for (auto b : out) assert(b == 0xa5); }
        ++checks;
    }
    frame[0] = 0x88; frame[1] = 0x41; frame[24] = 3;
    assert(txCommand(out, 68, frame, 30, 7, 0, true, true, layout));
    assert(layout.headerBytes == 26 && layout.bodyOffset == 64 && layout.bodyBytes == 4);
    assert(get16(out + 8) == 0x2d00 && get16(out + 6) == 0);
    assert(!txCommand(out, 67, frame, 30, 7, 0, true, true, layout));
    assert(!txCommand(out, sizeof(out), frame, 25, 7, 0, true, true, layout));
    frame[24] = 0x83; assert(!txCommand(out, sizeof(out), frame, 30, 7, 0, true, true, layout));
    frame[0] = 0xb0; frame[1] = 0; frame[24] = 1;
    assert(txCommand(out, sizeof(out), frame, 30, 7, 0, false, false, layout));
    assert(get16(out + 6) == 6 && get16(out + 8) == 0xc00); checks += 8;
    wipe(key, sizeof(key)); for (auto b : key) assert(!b);
    printf("BE201 native key/TX checks passed: %u; all frame controls, bounds and QoS padding\n", checks);
}
