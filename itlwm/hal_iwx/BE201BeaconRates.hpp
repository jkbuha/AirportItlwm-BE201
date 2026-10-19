// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include "BE201RxView.hpp"
#include "BE201Channels.hpp"
#include <stdint.h>
#include <string.h>
namespace be201_airport {
struct BeaconRates { uint8_t bssid[6]; unsigned channel,legacy,basic; };
// Preserve AP-advertised basic bits before net80211_fix_rate replaces them
// with local supported-rate flags. No retained RX DMA pointer or key data.
inline bool advertisedLegacyRates(const uint8_t *data,unsigned length,unsigned channel,unsigned &legacy,unsigned &basic){
    legacy=basic=0;
    if(!data || length>2304 || !legacyChannel(channel))return false;
    const unsigned values[12]={2,4,11,22,12,18,24,36,48,72,96,108};
    bool supported=false,extended=false;
    for(unsigned pos=0;pos<length;){
        if(length-pos<2)return false;unsigned id=data[pos++],n=data[pos++];
        if(n>length-pos)return false;
        if(id==1 || id==50){
            if(!n || (id==1 && (n>8 || supported)) || (id==50 && extended))return false;
            if(id==1)supported=true;else extended=true;
            for(unsigned i=0;i<n;++i){unsigned rate=data[pos+i],bit=0;
                for(unsigned j=0;j<12;++j)if((rate&127)==values[j])bit=1U<<j;
                if((rate&128) && !bit)return false;legacy|=bit;if(rate&128)basic|=bit;
            }
        }
        if(id==3 && (n!=1 || data[pos]!=channel))return false;
        pos+=n;
    }
    return supported && legacy && basic && !(basic&~legacy);
}
inline bool beaconRates(const uint8_t *record,unsigned bytes,BeaconRates &out){
    out={};BE201RxView view{};
    if(!BE201RxView::parse(record,bytes,view) || view.headerBytes!=24 || view.hardwareCcmp)return false;
    unsigned subtype=view.header[0]&0xfc;if(subtype!=0x80 && subtype!=0x50)return false;
    unsigned length=view.bodyBytes;
    // Native stage44's verified management RX retains a four-byte FCS.
    // RxView already strips it when MIC_CRC_LEN reports it; support older zero flags too.
    unsigned tail=(record[2]>>4)*2;if(tail!=0 && tail!=4)return false;
    if(!tail){if(length<4)return false;length-=4;}
    if(length<12 || !legacyChannel(record[42]))return false;
    memcpy(out.bssid,view.header+16,6);unsigned address=0;for(auto b:out.bssid)address|=b;
    if(!address || (out.bssid[0]&1))return false;out.channel=record[42];
    return advertisedLegacyRates(view.body+12,length-12,out.channel,out.legacy,out.basic);
}

class BeaconRateCache {
    struct Entry {BeaconRates rates{};uint64_t seen=0;bool valid=false;};
    static constexpr unsigned Capacity=32;
    Entry entries[Capacity]{};unsigned next=0;
public:
    bool observe(const uint8_t *record,unsigned bytes,uint64_t now){
        BeaconRates value;if(!beaconRates(record,bytes,value))return false;
        for(auto &entry:entries)if(entry.valid && entry.rates.channel==value.channel && !memcmp(entry.rates.bssid,value.bssid,6)){
            entry.rates=value;entry.seen=now;return true;
        }
        entries[next]={value,now,true};next=(next+1)%Capacity;return true;
    }
    const BeaconRates *find(const uint8_t bssid[6],unsigned channel,uint64_t now)const{
        for(const auto &entry:entries)if(entry.valid && entry.rates.channel==channel && !memcmp(entry.rates.bssid,bssid,6) &&
            now>=entry.seen && now-entry.seen<=30000000000ULL)return &entry.rates;
        return nullptr;
    }
};
}
