// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
namespace be201_airport {
// net80211 order is BE/BK/VI/VO; firmware order is BK/BE/VI/VO.
struct LinkParameters {
    struct Ac {
        unsigned ecwmin=4,ecwmax=10,aifsn=2,txop=0;
        bool valid()const{return ecwmin<=ecwmax && ecwmax<=15 && aifsn>=1 && aifsn<=15 && txop<=2047;}
        bool same(const Ac &v)const{return ecwmin==v.ecwmin && ecwmax==v.ecwmax && aifsn==v.aifsn && txop==v.txop;}
    } ac[4]{};
    bool qos=false,legacy=false,sourceValid=true;
    unsigned protection=0;
    bool same(const LinkParameters &v)const{
        if(qos!=v.qos || legacy!=v.legacy || sourceValid!=v.sourceValid || protection!=v.protection)return false;
        for(unsigned i=0;i<4;++i)if(!ac[i].same(v.ac[i]))return false;
        return true;
    }
    unsigned qosFlags(bool ht)const{return legacy?(ht?3:2):((qos?1U:0U)|(ht?2U:0U));}
    static unsigned firmwareAc(unsigned index){return index<2?(index^1):index;}
    static unsigned protectionFlags(bool erp,bool ht,unsigned mode,unsigned width){
        unsigned flags=erp?1:0; // LINK_PROT_FLG_TGG_PROTECT, not old MAC_CONTEXT bits
        if(ht && (mode==1 || mode==3 || (mode==2 && width)))flags|=6;
        return flags;
    }
};
// Called under the existing net80211 gate. The AP parameters are already parsed
// by net80211; copy values, never retain an AP node across a command wait.
template<class IC,class Node>
LinkParameters captureLinkParameters(const IC *ic,const Node *node,bool qos,bool erp,bool ht,unsigned width,bool legacy){
    LinkParameters p{};p.legacy=legacy;
    if(!ic || !node)return p;
    if(legacy)return p; // exact stage87 timing and flags for a bounded comparison
    p.qos=qos;
    p.protection=LinkParameters::protectionFlags(erp,ht,node->ni_htop1&3,width);
    if(!p.qos)return p;
    for(unsigned i=0;i<4;++i){
        const auto &a=ic->ic_edca_ac[i];
        p.ac[i]={a.ac_ecwmin,a.ac_ecwmax,a.ac_aifsn,a.ac_txoplimit};
        if(!p.ac[i].valid())p.sourceValid=false;
    }
    if(!p.sourceValid){
        // Do not overflow shifts or the firmware's 16-bit microsecond TXOP.
        // Malformed AP timing must not break association or reach firmware.
        for(unsigned i=0;i<4;++i)p.ac[i]={};
        p.qos=false;
    }
    return p;
}
}
