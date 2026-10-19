// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include <stdint.h>
#include <stddef.h>
namespace be201_airport {
// Pinned Linux iwl_unii9_nvm_channels prefix (14 low-band, 37 high-band).
// 6GHz has overlapping channel numbers and requires a separate future path.
constexpr unsigned LegacyNvmCount=51;
constexpr uint8_t LegacyNvmChannels[LegacyNvmCount]={
 1,2,3,4,5,6,7,8,9,10,11,12,13,14,
 36,40,44,48,52,56,60,64,68,72,76,80,84,88,92,96,
 100,104,108,112,116,120,124,128,132,136,140,144,
 149,153,157,161,165,169,173,177,181};
inline unsigned legacyNvmIndex(unsigned channel){
 if(channel>=1 && channel<=13)return channel-1;
 for(unsigned i=14;i<LegacyNvmCount;++i)if(LegacyNvmChannels[i]==channel)return i;
 return LegacyNvmCount;
}
inline bool legacyChannel(unsigned channel){return legacyNvmIndex(channel)<LegacyNvmCount;}
inline unsigned nvm32(const uint8_t *p){return unsigned(p[0])|unsigned(p[1])<<8|unsigned(p[2])<<16|unsigned(p[3])<<24;}
inline unsigned nvmLegacyProfile(const uint8_t *nvm,size_t bytes,unsigned channel){
 if(!nvm || bytes!=488 || (nvm32(nvm)&1))return 0;
 unsigned index=legacyNvmIndex(channel),count=nvm32(nvm+24),sku=nvm32(nvm+8);
 if(index>=LegacyNvmCount || index>=count || count>115)return 0;
 if(channel>14 && ((count!=110 && count!=115) || !(sku&2)))return 0;
 if(channel<14 && !(sku&1))return 0;
 return nvm32(nvm+28+4*index);
}
}
