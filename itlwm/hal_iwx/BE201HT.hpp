// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
namespace be201_airport {
struct Ht20Profile {
    bool enabled=false,sgi=false,mimoProtection=false;
    unsigned mcs[2]{},ampduFactor=0,ampduDensity=0;
    bool valid() const {
        if(!enabled)return !sgi && !mimoProtection && !mcs[0] && !mcs[1] && !ampduFactor && !ampduDensity;
        return mcs[0] && !(mcs[0]&~255U) && !(mcs[1]&~255U) && ampduFactor<=3 && ampduDensity<=7;
    }
};
inline Ht20Profile ht20Profile(const unsigned char *peerMcs,unsigned streams,unsigned caps,unsigned ampdu){
    Ht20Profile p{};if(!peerMcs || !streams || streams>2 || !peerMcs[0])return p;
    p.enabled=true;p.mcs[0]=peerMcs[0];
    const unsigned smps=(caps>>2)&3;
    p.mcs[1]=(streams==2 && smps!=0 && smps!=2)?peerMcs[1]:0;
    p.mimoProtection=smps==1 && p.mcs[1];p.sgi=bool(caps&0x20);
    p.ampduFactor=ampdu&3;p.ampduDensity=(ampdu>>2)&7;return p;
}
// rate_n_flags HT v2/v3 share format/width/GI. Distinguish their NSS bits;
// reject ambiguous/reserved low bits rather than inventing a stream count.
inline bool ht20Rate(unsigned rate,unsigned &mcs,unsigned &halfMbps){
    if(((rate>>8)&7)!=2 || ((rate>>11)&7)!=0 || (rate&0xc8) || (rate&0x30)==0x30 || ((rate>>20)&7)>1)return false;
    const unsigned values[]={13,26,39,52,78,104,117,130};
    unsigned nss=(rate&0x30)?2:1;mcs=(rate&7)+8*(nss-1);
    halfMbps=values[rate&7]*nss;
    if(rate&(1U<<20))halfMbps=(halfMbps*10+4)/9;
    return true;
}
}
