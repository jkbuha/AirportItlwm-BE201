#pragma once
#include "BE201RxView.hpp"
// Read-only inspection of frames accepted by the unchanged stage64 parser.
// IV candidates are observations, not instructions to relocate bytes.
struct BE201RxAudit {
    bool group=false,qos=false,padded=false,amsdu=false,currentIV=false,alternateIV=false;
    unsigned sequence=0,tid=0,subframe=0,sampleBytes=0;
    unsigned char sample[12]{};
    static bool validIV(const unsigned char *p,unsigned n){
        return n>=8 && p[2]==0 && (p[3]&0x3f)==0x20;
    }
    static bool inspect(const unsigned char *record,unsigned bytes,BE201RxAudit &out){
        BE201RxView v{};
        if(!BE201RxView::parse(record,bytes,v)||!v.hardwareCcmp)return false;
        BE201RxAudit a{};
        a.group=(v.header[4]&1)!=0;a.qos=(v.header[0]&0x80)!=0;
        a.padded=(record[3]&0x20)!=0;a.amsdu=(record[3]&0x40)!=0;
        a.subframe=record[4];a.sequence=BE201RxView::le16(v.header+22);
        if(a.qos){unsigned q=24+((BE201RxView::le16(v.header)&0x300)==0x300?6:0);a.tid=v.header[q]&15;}
        const unsigned char *raw=v.header+v.headerBytes;
        unsigned available=BE201RxView::le16(record)-v.headerBytes;
        a.currentIV=validIV(v.body,v.bodyBytes);
        a.alternateIV=validIV(raw,available);
        a.sampleBytes=available<sizeof(a.sample)?available:sizeof(a.sample);
        for(unsigned i=0;i<a.sampleBytes;++i)a.sample[i]=raw[i];
        out=a;return true;
    }
};
