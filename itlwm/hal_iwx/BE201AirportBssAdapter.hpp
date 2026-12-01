// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include "BE201NativeBss.hpp"
#include "BE201BeaconRates.hpp"

inline bool be201AirportBss(const ieee80211com *ic, const ieee80211_node *node,
                            be201_airport::Bss &bss,const be201_airport::BeaconRateCache *rateCache=nullptr,uint64_t now=0,unsigned *rateSource=nullptr) {
    bss = {};
    if(rateSource)*rateSource=0;
    if (!ic || !node || !node->ni_chan || node->ni_rates.rs_nrates > IEEE80211_RATE_MAXSIZE) return false;
    memcpy(bss.local, ic->ic_myaddr, 6); memcpy(bss.peer, node->ni_bssid, 6);
    bss.channel = ieee80211_chan2ieee(const_cast<ieee80211com *>(ic), node->ni_chan);
    bss.aid = node->ni_associd & 0x3fff;
    bss.beaconTU = node->ni_intval; bss.dtimPeriod = node->ni_dtimperiod;
    bss.shortPreamble = node->ni_capinfo & IEEE80211_CAPINFO_SHORT_PREAMBLE;
    bss.shortSlot = node->ni_capinfo & IEEE80211_CAPINFO_SHORT_SLOTTIME;
    const unsigned legacy[12] = {2, 4, 11, 22, 12, 18, 24, 36, 48, 72, 96, 108};
    for (unsigned i = 0; i < node->ni_rates.rs_nrates; ++i) {
        unsigned rate = node->ni_rates.rs_rates[i];
        for (unsigned j = 0; j < 12; ++j) if ((rate & IEEE80211_RATE_VAL) == legacy[j]) {
            bss.legacyRates |= 1U << j;
            if (rate & IEEE80211_RATE_BASIC) bss.basicRates |= 1U << j;
        }
    }
    unsigned advertisedLegacy=0,advertisedBasic=0;
    // Prefer this AP's saved IEs over a shared cache that may evict it.
    if(be201_airport::advertisedLegacyRates(node->ni_rsnie_tlv,node->ni_rsnie_tlv_len,
        bss.channel,advertisedLegacy,advertisedBasic)){
        bss.basicRates=advertisedBasic;if(rateSource)*rateSource=1;
    }else if(rateCache){auto advertised=rateCache->find(bss.peer,bss.channel,now);
        if(advertised){bss.basicRates=advertised->basic;if(rateSource)*rateSource=2;}}

    return bss.valid();
}
