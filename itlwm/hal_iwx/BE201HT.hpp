// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
namespace be201_airport {
// An opt-in width comparison must stay on the same peer. Restore the prior
// BSSID selection only while we still own it; preserve later user AP choices.
struct WidthTrialPeer {
    bool active=false,previousPinned=false;
    unsigned char previous[6]{},trial[6]{};
    static bool equal(const unsigned char *a,const unsigned char *b){
        for(unsigned i=0;i<6;++i)if(a[i]!=b[i])return false;return true;
    }
    bool matches(const unsigned char *peer)const{return active && equal(peer,trial);}
    bool arm(bool &pinned,unsigned char desired[6],const unsigned char peer[6]){
        unsigned any=0;for(unsigned i=0;i<6;++i)any|=peer[i];
        if(active || !any || (peer[0]&1) || (pinned && !equal(desired,peer)))return false;
        previousPinned=pinned;
        for(unsigned i=0;i<6;++i){previous[i]=desired[i];trial[i]=peer[i];desired[i]=peer[i];}
        pinned=active=true;return true;
    }
    bool release(bool &pinned,unsigned char desired[6]){
        bool owned=active && pinned && equal(desired,trial);
        if(owned){pinned=previousPinned;for(unsigned i=0;i<6;++i)desired[i]=previous[i];}
        active=false;return owned;
    }
};
struct Ht20Profile {
    bool enabled=false,sgi=false,mimoProtection=false,sgi20=false,ldpc=false;
    unsigned width=0,control=0;
    unsigned mcs[2]{},ampduFactor=0,ampduDensity=0;
    bool valid() const {
        if(!enabled)return !sgi && !mimoProtection && !mcs[0] && !mcs[1] && !ampduFactor && !ampduDensity && !width && !control && !sgi20 && !ldpc;
        return width<=1 && (width? (control==0 || control==4):(!control && !sgi20)) && mcs[0] && !(mcs[0]&~255U) && !(mcs[1]&~255U) && ampduFactor<=3 && ampduDensity<=7;
    }
};
inline Ht20Profile ht20Profile(const unsigned char *peerMcs,unsigned streams,unsigned caps,unsigned ampdu){
    Ht20Profile p{};if(!peerMcs || !streams || streams>2 || !peerMcs[0])return p;
    p.enabled=true;p.mcs[0]=peerMcs[0];
    const unsigned smps=(caps>>2)&3;
    p.mcs[1]=(streams==2 && smps!=0 && smps!=2)?peerMcs[1]:0;
    p.mimoProtection=smps==1 && p.mcs[1];p.sgi=bool(caps&0x20);p.ldpc=bool(caps&1);
    p.ampduFactor=ampdu&3;p.ampduDensity=(ampdu>>2)&7;return p;
}
// NVM eligibility is supplied by nvm40Offset; AP operation must agree.
inline Ht20Profile widen40(Ht20Profile p,unsigned caps,unsigned operation,unsigned permittedOffset){
 unsigned offset=operation&3;
 if(!p.enabled || !p.valid() || p.width || !(caps&2) || !(operation&4) ||
    (offset!=1 && offset!=3) || offset!=permittedOffset)return p;
 p.width=1;p.control=offset==1?0:4;p.sgi20=p.sgi;p.sgi=bool(caps&64);return p;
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
inline bool htRate(unsigned rate,unsigned &mcs,unsigned &halfMbps){
 unsigned width=(rate>>11)&7;
 if(width==0)return ht20Rate(rate,mcs,halfMbps);
 if(width!=1 || !ht20Rate(rate&~(7U<<11),mcs,halfMbps))return false;
 const unsigned values[]={27,54,81,108,162,216,243,270};
 halfMbps=values[rate&7]*(mcs>=8?2:1);
 if(rate&(1U<<20))halfMbps=(halfMbps*10+4)/9;
 return true;
}

// Native descriptor rate_n_flags v3. Count only validated HT descriptors from
// the current protected AP; these counts precede duplicate/reorder filtering.
struct HtRxCounts {
 unsigned width[2]{},gi[2]{},coding[2]{};
 bool observe(unsigned rate){
  unsigned mcs=0,halfMbps=0;if(!htRate(rate,mcs,halfMbps))return false;
  ++width[(rate>>11)&7];++gi[(rate>>20)&1];++coding[(rate>>16)&1];return true;
 }
};

}
