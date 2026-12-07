// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
// Included after the native scan wire builder and endian helpers.
namespace be201 {
// Linux gates Location Aware Regulatory on both NVM and firmware capability1.
// Validate the whole TLV stream; truncated capabilities must not relax policy.
inline bool firmwareLarSupported(View image){
 if(!image.data || image.size<88)return false;bool supported=false;
 for(size_t pos=88;pos<image.size;){
  if(image.size-pos<8)return false;
  unsigned tag=le32(image.data+pos),bytes=le32(image.data+pos+4);pos+=8;
  size_t padded=(size_t(bytes)+3)&~size_t(3);if(padded>image.size-pos)return false;
  if(tag==30){if(bytes!=8)return false;
   if(le32(image.data+pos)==0)supported|=bool(le32(image.data+pos+4)&2U);
  }
  pos+=padded;
 }
 return supported;
}
inline bool nvmLarEnabled(View nvm,bool supported){
 return supported && nvm.data && nvm.size==488 && !(le32(nvm.data)&1U) && le32(nvm.data+20)==1;
}

struct ScanMccHint {
 bool valid=false;uint16_t mcc=0;unsigned source=0;
 void reset(){valid=false;mcc=0;source=0;}
 bool load(View data){
  reset();if(!data.data || data.size!=4)return false;
  unsigned country=le16(data.data),a=country>>8,b=country&255,origin=data.data[2];
  if(!((a>='A' && a<='Z' && b>='A' && b<='Z') || country==0x3030) || country==0x5a5a ||
     !((origin<=7 && origin!=6) || origin==9 || origin==16))return false;
  mcc=uint16_t(country);source=origin;valid=true;return true;
 }
 void command(uint8_t (&out)[28])const{
  memset(out,0,sizeof out);unsigned country=valid?mcc:0x5a5a;
  out[0]=uint8_t(country);out[1]=uint8_t(country>>8);out[2]=uint8_t(valid?source:16);
 }
};
// Firmware106 advertises MCC response version9, using the packed v8 layout
// consumed by pinned Linux mld/mcc.c. Never infer permission from NVM alone.
struct ScanRegulatory {
 bool valid=false;unsigned count=0,status=0,source=0,cap=0;uint16_t mcc=0,profiles[115]{};
 void reset(){valid=false;count=status=source=cap=0;mcc=0;memset(profiles,0,sizeof profiles);}
 bool load(View reply,unsigned version){
  reset();if(version!=9 || !reply.data || reply.size<24)return false;
  unsigned n=le32(reply.data+20),result=le32(reply.data);uint16_t country=le16(reply.data+4);
  unsigned origin=reply.data[16],a=country>>8,b=country&255;
  bool alpha=(a>='A' && a<='Z' && b>='A' && b<='Z') || country==0x3030;
  if((n!=110 && n!=115) || reply.size!=24+size_t(n)*4 || result>1 || !alpha || country==0x5a5a ||
     !((origin<=7 && origin!=6) || origin==9 || origin==16))return false;
  for(unsigned i=0;i<n;++i)profiles[i]=uint16_t(le32(reply.data+24+4*i));
  count=n;status=result;source=origin;cap=le32(reply.data+8);mcc=country;valid=true;return true;
 }
 bool permits(View nvm,unsigned channel,bool larSupported=false)const{
  if(!valid || !nvm.data || nvm.size!=488 || count!=le32(nvm.data+24))return false;
  unsigned index=be201_airport::legacyNvmIndex(channel);
  if(index>=be201_airport::LegacyNvmCount || index>=count)return false;
  unsigned hardware=be201_airport::nvmLegacyProfile(nvm.data,nvm.size,channel),current=profiles[index];
  const unsigned required=1U|8U; // VALID and ACTIVE; RADAR stays passive.
  // LAR's current firmware profile supersedes the static ACTIVE bit.
  // Keep existing hardware channel validity and RADAR exclusions. Never
  // grant active probing without current firmware VALID+ACTIVE permission.
  return (hardware&1U) && (current&required)==required && !((hardware|current)&16U) &&
         (nvmLarEnabled(nvm,larSupported) || (hardware&8U));
 }
 // MCC response9 uses REG_CAPA_V5_80MHZ_ALLOWED, bit4. Each constituent
 // channel must independently permit20/40/80MHz; ACTIVE is a scan permission,
 // not a restriction on a client joining an AP on a DFS/passive channel.
 bool permits80(View nvm,unsigned channel)const{
  if(!valid || !(cap&16U) || !be201_airport::nvm80(nvm.data,nvm.size,channel) || count!=le32(nvm.data+24))return false;
  unsigned center=be201_airport::center80(channel),required=1U|(1U<<8)|(1U<<9)|(1U<<10);
  for(unsigned ch=center-6;ch<=center+6;ch+=4){unsigned index=be201_airport::legacyNvmIndex(ch);
   if(index>=count || (profiles[index]&required)!=required)return false;}
  return true;
 }
 unsigned activeCount(View nvm,bool larSupported=false,bool highOnly=false)const{
  unsigned result=0;for(unsigned i=0;i<be201_airport::LegacyNvmCount;++i)
   if((!highOnly || be201_airport::LegacyNvmChannels[i]>14) && permits(nvm,be201_airport::LegacyNvmChannels[i],larSupported))++result;return result;
 }
};
// A complete wildcard probe: 24-byte management header + empty SSID,
// then band-specific supported/extended rates. No invented HT/VHT/HE IEs.
inline void wildcardProbe(be201_scan::iwl_scan_probe_req &probe,const uint8_t mac[6]){
 memset(&probe,0,sizeof probe);probe.mac_header.len=26;
 probe.buf[0]=0x40;memset(probe.buf+4,255,6);memcpy(probe.buf+10,mac,6);memset(probe.buf+16,255,6);
 const uint8_t low[]={1,8,2,4,11,22,12,18,24,36,50,4,48,72,96,108};
 const uint8_t high[]={1,8,12,18,24,36,48,72,96,108};
 probe.band_data[0].offset=26;probe.band_data[0].len=sizeof low;memcpy(probe.buf+26,low,sizeof low);
 probe.band_data[1].offset=26+sizeof low;probe.band_data[1].len=sizeof high;memcpy(probe.buf+26+sizeof low,high,sizeof high);
}
inline unsigned enableActiveScan(be201_scan::iwl_scan_req_umac_v18 &request,View nvm,
                                const uint8_t mac[6],const ScanRegulatory &reg,bool connected,bool larSupported=false){
 if(!connected || !reg.valid || !mac || (mac[0]&1))return 0;
 auto &p=request.scan_params;unsigned count=0;
 // Do not turn diagnostic surveys or initial scans into active scans.
 if(!(p.general_params.flags&(1U<<3)) || p.general_params.passive_dwell[0]!=110 ||
    !p.channel_params.count || p.channel_params.count>SCAN_MAX_NUM_CHANS_V4)return 0;
 unsigned any=0;for(unsigned i=0;i<6;++i)any|=mac[i];if(!any)return 0;
 for(unsigned i=0;i<p.channel_params.count && i<SCAN_MAX_NUM_CHANS_V4;++i){
  auto &channel=p.channel_params.channel_config[i];
  if(reg.permits(nvm,channel.channel_num,larSupported)){channel.flags|=1U;++count;}
 }
 if(count){
  p.general_params.flags&=~(1U<<11); // Per-channel SSID bit0 selects wildcard probing.
  p.general_params.flags|=1U<<7; // Linux adaptive dwell, active channels only.
  wildcardProbe(p.probe_params.preq,mac);
  // direct_scan[0] is the zero-length wildcard SSID; all remaining bits are zero.
 }
 return count;
}
// 2026-12-04: keep only the channels macOS asked for (WCL channel bitmap, bit n = channel n), as
// iwx/iwm do via scanChannelSelected. Instant Hotspot asks for the iPhone's one channel; scanning all
// 20 active channels took ~11 s per attempt. Leaves the request untouched if nothing would remain.
inline unsigned restrictScanChannels(be201_scan::iwl_scan_req_umac_v18 &request,const uint8_t bitmap[32]){
 auto &p=request.scan_params;unsigned n=p.channel_params.count,kept=0;
 if(!bitmap || !n || n>SCAN_MAX_NUM_CHANS_V4)return 0;
 for(unsigned i=0;i<n;++i){unsigned ch=p.channel_params.channel_config[i].channel_num;
  if(ch<256 && (bitmap[ch/8]&(1U<<(ch%8))))++kept;}
 if(!kept || kept==n)return kept==n?n:0;
 unsigned out=0;
 for(unsigned i=0;i<n;++i){unsigned ch=p.channel_params.channel_config[i].channel_num;
  if(ch<256 && (bitmap[ch/8]&(1U<<(ch%8)))){if(out!=i)p.channel_params.channel_config[out]=p.channel_params.channel_config[i];++out;}}
 for(unsigned i=out;i<n;++i)memset(&p.channel_params.channel_config[i],0,sizeof p.channel_params.channel_config[i]);
 p.channel_params.count=uint8_t(out);return out;
}
// 2026-12-03: macOS asked for a named network (Instant Hotspot's hidden iPhone hotspot, or another hidden SSID).
// As Linux iwl_scan_build_ssids does for one SSID: direct_scan[0] carries the name and per-channel bit0 selects
// it; the firmware puts it into the template's empty SSID IE. Only channels where the current regulatory
// profile permits active probing; radar/passive channels stay passive. Also when not associated.
inline unsigned enableDirectedScan(be201_scan::iwl_scan_req_umac_v18 &request,View nvm,const uint8_t mac[6],
                                   const ScanRegulatory &reg,const uint8_t *ssid,unsigned length,bool larSupported=false){
 if(!ssid || !length || length>32 || !reg.valid || !mac || (mac[0]&1))return 0;
 auto &p=request.scan_params;
 if(p.general_params.passive_dwell[0]!=110 || !p.channel_params.count || p.channel_params.count>SCAN_MAX_NUM_CHANS_V4)return 0;
 unsigned any=0;for(unsigned i=0;i<6;++i)any|=mac[i];if(!any)return 0;
 unsigned count=0;
 for(unsigned i=0;i<p.channel_params.count && i<SCAN_MAX_NUM_CHANS_V4;++i){
  auto &channel=p.channel_params.channel_config[i];
  if(reg.permits(nvm,channel.channel_num,larSupported)){channel.flags|=1U;++count;}
 }
 if(count){
  p.general_params.flags&=~(1U<<11);
  p.general_params.flags|=1U<<7;
  wildcardProbe(p.probe_params.preq,mac);
  memset(&p.probe_params.direct_scan[0],0,sizeof p.probe_params.direct_scan[0]);
  p.probe_params.direct_scan[0].id=0;p.probe_params.direct_scan[0].len=uint8_t(length);
  memcpy(p.probe_params.direct_scan[0].ssid,ssid,length);
 }
 return count;
}
}
