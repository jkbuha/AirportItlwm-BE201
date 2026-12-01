// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include "be201_native/be201_wire.hpp"
namespace be201_airport {
struct ScanEbsCaps { bool supported=false,fragmented=false; };
// Parse the actual image, never assume capabilities from a firmware filename.
inline ScanEbsCaps scanEbsCaps(be201::View image){
    ScanEbsCaps out{};bool flags=false,frag=false;
    if(!image.data || image.size<88)return out;
    for(size_t pos=88;pos<image.size;){
        if(image.size-pos<8)return {};
        unsigned tag=be201::le32(image.data+pos),bytes=be201::le32(image.data+pos+4);pos+=8;
        size_t padded=(size_t(bytes)+3)&~size_t(3);
        if(padded>image.size-pos)return {};
        if(tag==18){
            if(bytes<4 || bytes%4)return {};
            flags|=bool(be201::le32(image.data+pos)&(1U<<25));
        }
        if(tag==29){
            if(bytes!=8)return {};
            if(be201::le32(image.data+pos)==1)
                frag|=bool(be201::le32(image.data+pos+4)&(1U<<12)); // API bit44
        }
        pos+=padded;
    }
    out.supported=flags;out.fragmented=flags&&frag;return out;
}
struct ScanCompletion {
    unsigned uid=0,status=0,ebs=0;
    static bool parse(const uint8_t *data,unsigned bytes,ScanCompletion &out){
        out={};if(!data || bytes!=16)return false;
        out.uid=be201::le32(data);out.status=data[6];out.ebs=data[7];
        return out.uid==0 && (out.status==1 || out.status==2) && out.ebs<=3;
    }
};
struct ScanEbsPolicy {
    ScanEbsCaps caps{};bool failed=false,warm=false;
    void reset(ScanEbsCaps value){caps=value;failed=false;warm=false;}
    bool use(bool associated,bool survey,bool fragmented)const{
        return caps.supported && warm && !failed && associated && !survey && (!fragmented || caps.fragmented);
    }
    void complete(bool valid,const ScanCompletion &value,bool requested){
        if(!valid){failed=true;return;}
        // Linux disables EBS after FAILED / CHAN_NOT_FOUND, but not INACTIVE.
        if((value.ebs!=0 && value.ebs!=3) || (requested && value.status!=1))failed=true;
        if(value.status==1 && !requested)warm=true;
    }
};
}
