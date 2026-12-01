// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// Gate-owned, bounded scalar evidence after encapsulation. No packet/address/
// key is retained, and no admission, framing or submission decision is changed.
struct BE201TxAudit {
    unsigned samples=0,sourceLocal=0,sourceBss=0,receiverPeer=0,localBss=0;
    unsigned toDS=0,qos=0,protectedFrames=0,installedKey=0,authorizedFrames=0;
    unsigned nodeQoS=0,ht=0;
    bool record(const uint8_t *frame,size_t bytes,const uint8_t *local,
                const uint8_t *bssLocal,const uint8_t *peer,bool keyKnown,
                bool authorized,bool peerQoS,bool negotiatedHT){
        if(samples>=64 || !frame || !local || !bssLocal || !peer ||
           bytes<24 || bytes>2304 || (frame[0]&15)!=8)return false;
        const unsigned header=(frame[0]&128)?26+((frame[1]&128)?4:0):24;
        if(bytes<header)return false;
        ++samples;
        sourceLocal+=memcmp(frame+10,local,6)==0;
        sourceBss+=memcmp(frame+10,bssLocal,6)==0;
        receiverPeer+=memcmp(frame+4,peer,6)==0;
        localBss+=memcmp(local,bssLocal,6)==0;
        toDS+=(frame[1]&3)==1;qos+=bool(frame[0]&128);
        protectedFrames+=bool(frame[1]&64);installedKey+=keyKnown;
        authorizedFrames+=authorized;nodeQoS+=peerQoS;ht+=negotiatedHT;
        return true;
    }
};
