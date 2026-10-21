// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
// Included after the native View/endian helpers in be201_wire.hpp.
namespace be201 {
struct __attribute__((packed)) TlcConfigV6 {
 uint32_t staMask,phyId;uint8_t width,mode,chains,sgi;
 uint16_t flags,legacyRates;uint32_t htRates[2][3];uint16_t maxMpdu,maxTxOp;
};
static_assert(sizeof(TlcConfigV6)==44,"Linux TLC_MNG_CONFIG API v6");
inline bool tlcConfig(TlcConfigV6 &out,uint16_t rates,unsigned chains,const be201_airport::Ht20Profile *ht=nullptr,const be201_airport::VhtProfile *vht=nullptr){
 memset(&out,0,sizeof(out));if(!rates||(rates&~4095U)||!chains||(chains&~3U))return false;
 out.staMask=2;out.phyId=0;out.chains=uint8_t(chains);out.legacyRates=rates;
 out.maxMpdu=2304;
 if(ht){if(!ht->valid())return false;if(ht->enabled){
  if(ht->mcs[1] && chains!=3)return false;
  out.width=uint8_t(ht->width);out.mode=1;out.htRates[0][0]=ht->mcs[0];out.htRates[1][0]=ht->mcs[1];out.sgi=uint8_t((ht->sgi?(1U<<ht->width):0)|(ht->sgi20?1U:0));
  if(ht->ldpc)out.flags|=2; // IWL_TLC_MNG_CFG_FLAGS_LDPC_MSK
 }}
 if(vht){if(!vht->valid())return false;if(vht->enabled){
  if(!ht || !ht->enabled || (vht->mcs[1] && chains!=3))return false;
  out.mode=2;out.width=uint8_t(vht->width);out.htRates[0][0]=vht->mcs[0];out.htRates[1][0]=vht->mcs[1];
  // Preserve negotiated HT SGI on20/40MHz, add separately negotiated VHT SGI80.
  out.sgi=uint8_t((ht->sgi20 || (!ht->width && ht->sgi)?1U:0)|(ht->width && ht->sgi?2U:0)|(vht->sgi80?4U:0));
  out.flags=vht->ldpc?2:0;
 }}
 return true; // No TX aggregation; zero TXOP limit; max MPDU remains2304.
}
inline bool firmwareCommandVersion(View image,unsigned command,unsigned group,unsigned &version,bool notification=false){
 if(image.size<88)return false;for(size_t pos=88;pos<image.size;){if(image.size-pos<8)return false;
  unsigned tag=le32(image.data+pos),bytes=le32(image.data+pos+4);pos+=8;
  size_t padded=(size_t(bytes)+3)&~size_t(3);if(padded>image.size-pos)return false;
  if(tag==48){if(bytes%4)return false;for(unsigned off=0;off<bytes;off+=4){auto entry=image.data+pos+off;if(entry[0]==command&&entry[1]==group){version=entry[notification?3:2];return true;}}}
  pos+=padded;
 }return false;
}
inline bool apLegacyRates(View record,const uint8_t ap[6],uint16_t &rates){
 rates=0;if(record.size<104)return false;unsigned bytes=le16(record.data);auto frame=record.data+64;
 if(bytes<40||bytes>record.size-64||(record.data[3]&32)||(le32(record.data+12)&3)!=3||memcmp(frame+16,ap,6)||((le16(frame)&252)!=128&&(le16(frame)&252)!=80))return false;
 const uint8_t values[12]={2,4,11,22,12,18,24,36,48,72,96,108};
 for(unsigned pos=36;pos<bytes-4;){if(bytes-4-pos<2)return false;unsigned length=frame[pos+1];if(length>bytes-4-pos-2)return false;
  if(frame[pos]==1||frame[pos]==50){if(!length||(frame[pos]==1&&length>8))return false;for(unsigned i=0;i<length;++i)for(unsigned j=0;j<12;++j)if((frame[pos+2+i]&127)==values[j])rates|=uint16_t(1U<<j);}
  pos+=2+length;
 }return rates!=0;
}
}
