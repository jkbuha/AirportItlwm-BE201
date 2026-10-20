#include "itlwm/hal_iwx/BE201NativeBss.hpp"
#include <cassert>
#include <cstdio>
int main() {
    using namespace be201_airport;
    Bss bss{{0x68, 1, 2, 3, 4, 5}, {0x64, 6, 7, 8, 9, 10}, 1, 0, 100, 3, 0xff0, 0x150, true, true};
    be201_mac::iwl_phy_context_cmd p; be201_mac::iwl_mac_config_cmd m;
    be201_mac::iwl_link_config_cmd l; be201_mac::iwl_sta_cfg_cmd s;
    unsigned checks = 0;
    for (unsigned ch = 0; ch < 256; ++ch) {
        bss.channel = ch;
        bool allowed = (ch >= 1 && ch <= 13) || (ch >= 36 && ch <= 144 && ch % 4 == 0) || (ch >= 149 && ch <= 181 && ch % 4 == 1);
        assert(bss.valid() == allowed); assert(phy(p, bss, false) == allowed);
        assert(mac(m, bss, false, false) == allowed);
        assert(link(l, bss, true, false) == allowed);
        assert(station(s, bss, false) == allowed); checks += 5;
        if (allowed) {
            assert(p.ci.channel == ch && p.ci.band == (ch<14 ? 1 : 0) && p.action == 1);
            assert(l.bi == 100 && l.dtim_interval == 300 && l.ofdm_rates == 0x15 && l.cck_rates == 0);
            assert(!memcmp(s.peer_link_address, bss.peer, 6) && !memcmp(m.local_mld_addr, bss.local, 6));
            assert(m.client.is_assoc == 0 && s.assoc_id == 0 && s.mfp == 1 && m.filter_flags == 12); checks += 4;
        }
    }
    bss.channel = 6;
    assert(!mac(m, bss, true, false)); assert(!mac(m, bss, false, true));
    for (unsigned aid = 1; aid <= 2007; ++aid) {
        bss.aid = aid;
        assert(mac(m, bss, true, false)); assert(m.client.assoc_id == aid && m.client.data_policy == 1);
        assert(mac(m, bss, true, true)); assert(m.client.data_policy == 0 && m.filter_flags == 12);
        assert(station(s, bss, true) && s.assoc_id == aid && s.mfp == 1);
        assert(station(s, bss, true, true) && s.assoc_id == aid && !s.mfp);
        assert(!station(s, bss, false, true));
        assert(link(l, bss, true, true) && l.modify_mask == 0x1e); checks += 8;
    }
    bss.aid = 2008; assert(!bss.valid()); bss.aid = 1;
    bss.basicRates = 0x1000; assert(!bss.valid()); bss.basicRates = 0x150;
    bss.peer[0] |= 1; assert(!bss.valid()); bss.peer[0] &= ~1;
    bss.beaconTU = 0; assert(!bss.valid());
    printf("BE201 generic BSS checks passed: %u; 256 channels, all valid AIDs, authorization and rates\n", checks + 6);
}
