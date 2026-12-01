// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include "BE201HT.hpp"
#include "BE201Channels.hpp"
namespace be201_airport {
// Native initial VHT scope: MCS0-7, at most two streams, 20/40/80MHz.
// Deliberately no 256QAM, 160/80+80, beamforming, STBC or A-MSDU advertisement.
struct VhtProfile {
 bool enabled=false,sgi80=false,ldpc=false;unsigned width=0,control=0,mcs[2]{},ampduFactor=0;
 bool valid()const{
  if(!enabled)return !sgi80 && !ldpc && !width && !control && !mcs[0] && !mcs[1] && !ampduFactor;
  return width<=2 && (width==0?!control:width==1?(control==0 || control==4):(control==1 || control==0 || control==4 || control==5)) &&
   mcs[0] && !(mcs[0]&~255U) && !(mcs[1]&~255U) && ampduFactor<=3;
 }
};
inline unsigned vhtMcsMap(unsigned streams){return streams==1?0xfffcU:streams==2?0xfff0U:0xffffU;}
inline unsigned center80(unsigned channel){
 const unsigned centers[]={42,58,106,122,138,155,171};
 for(auto c:centers)if(channel>=c-6 && channel<=c+6 && (channel-(c-6))%4==0)return c;
 return 0;
}
inline bool nvmVht(const uint8_t *nvm,size_t bytes){
 return nvm && bytes==488 && !(nvm32(nvm)&1) && (nvm32(nvm+8)&14U)==14U;
}
inline bool nvm80(const uint8_t *nvm,size_t bytes,unsigned channel){
 unsigned center=center80(channel);if(!center || !nvmVht(nvm,bytes))return false;
 constexpr unsigned required=1U|(1U<<8)|(1U<<9)|(1U<<10);
 for(unsigned ch=center-6;ch<=center+6;ch+=4)if((nvmLegacyProfile(nvm,bytes,ch)&required)!=required)return false;
 return true;
}
// Control position is distance from center, not the ordinal of the primary:
// -30/-10/+10/+30MHz -> 1/0/4/5, matching native PHY/Linux definitions.
inline bool vhtProfile(VhtProfile &out,unsigned peerRxMap,unsigned streams,unsigned caps,
                       unsigned width,unsigned channel,unsigned center,unsigned htControl){
 out={};if(!streams || streams>2 || channel<=14 || width>2 || !center80(channel))return false;
 VhtProfile p;p.enabled=true;p.width=width;p.ldpc=bool(caps&16U);p.sgi80=bool(caps&32U);
 for(unsigned i=0;i<streams;++i)if(((peerRxMap>>(i*2))&3)!=3)p.mcs[i]=255;
 if(width==1)p.control=htControl;
 if(width==2){if(center!=center80(channel))return false;
  int offset=int(channel)-int(center);p.control=offset==-6?1:offset==-2?0:offset==2?4:offset==6?5:8;
 }
 unsigned factor=(caps>>23)&7;p.ampduFactor=factor<3?factor:3;
 if(!p.valid())return false;out=p;return true;
}
struct VhtRate {unsigned mcs=0,nss=0,width=0,halfMbps=0;bool sgi=false,ldpc=false;};
inline bool vhtRate(unsigned rate,VhtRate &out){
 unsigned width=(rate>>11)&7,mcs=rate&15;
 if(((rate>>8)&7)!=3 || width>2 || mcs>7 || (rate&0xc0) || (rate&0x30)==0x30 || ((rate>>20)&7)>1)return false;
 const unsigned table[3][8]={{13,26,39,52,78,104,117,130},{27,54,81,108,162,216,243,270},{59,117,176,234,351,468,527,585}};
 VhtRate p;p.mcs=mcs;p.nss=(rate&0x30)?2:1;p.width=width;p.sgi=bool(rate&(1U<<20));p.ldpc=bool(rate&(1U<<16));
 // For80MHz use exact bits-per-symbol to avoid double rounding at2SS.
 if(width==2){const unsigned bits[]={117,234,351,468,702,936,1053,1170};
  p.halfMbps=(bits[mcs]*p.nss*5+(p.sgi?4:5))/(p.sgi?9:10);
 }else{p.halfMbps=table[width][mcs]*p.nss;if(p.sgi)p.halfMbps=(p.halfMbps*10+4)/9;}
 out=p;return true;
}
}
