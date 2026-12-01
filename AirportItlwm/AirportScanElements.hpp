// SPDX-License-Identifier: GPL-2.0
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
inline bool airportSecurityIE(const uint8_t *ie) {
    return ie[0]==48 || (ie[0]==221 && ie[1]>=4 &&
        ie[2]==0x00 && ie[3]==0x50 && ie[4]==0xf2 && ie[5]==1);
}
inline size_t airportCopyScanIEs(uint8_t *out,size_t capacity,const uint8_t *source,size_t bytes) {
    if(!out || !source)return 0;
    size_t valid=0;
    while(bytes-valid>=2) {
        size_t n=size_t(source[valid+1])+2;
        if(n>bytes-valid)break;
        valid+=n;
    }
    if(valid<=capacity){memcpy(out,source,valid);return valid;}
    size_t written=0;
    for(unsigned priority=0;priority<2;++priority) {
        for(size_t pos=0;pos<bytes;) {
            if(bytes-pos<2)break;
            size_t n=size_t(source[pos+1])+2;
            if(n>bytes-pos)break;
            if(airportSecurityIE(source+pos)==(priority==0) && n<=capacity-written) {
                memcpy(out+written,source+pos,n);written+=n;
            }
            pos+=n;
        }
    }
    return written;
}
