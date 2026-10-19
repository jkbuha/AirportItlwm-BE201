// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include <stdint.h>
#include <string.h>
struct BE201ScanSurvey {
    static constexpr unsigned Slots=4,MaxBytes=4096;
    struct Sample {uint32_t bytes=0;uint8_t record[MaxBytes]{};};
    bool enabled=false,longDwell=false;unsigned channel=0,count=0;
    uint32_t raw[256]{},valid[256]{},beacons[256]{};
    Sample samples[Slots]{};
    void reset(unsigned selected,bool longer){
        enabled=true;longDwell=longer;channel=selected;count=0;
        memset(raw,0,sizeof raw);memset(valid,0,sizeof valid);memset(beacons,0,sizeof beacons);memset(samples,0,sizeof samples);
    }
    void stop(){enabled=false;longDwell=false;channel=0;}
    void observe(const uint8_t *p,unsigned bytes,bool parsed){
        if(!enabled || !p || bytes<88)return;
        unsigned ch=p[42];++raw[ch];if(parsed)++valid[ch];
        unsigned subtype=p[64]&0xfc;
        if(subtype!=0x80 && subtype!=0x50)return;
        ++beacons[ch];
        if((channel && ch!=channel) || count==Slots)return;
        auto &sample=samples[count++];sample.bytes=bytes;
        unsigned take=bytes<MaxBytes?bytes:MaxBytes;memcpy(sample.record,p,take);
    }
};
