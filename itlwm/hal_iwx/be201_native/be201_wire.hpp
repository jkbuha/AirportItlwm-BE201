#include "../BE201HT.hpp"
#include "../BE201VHT.hpp"
// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include "native_abi.hpp"
#include "native_scan.hpp"
#include "native_mac.hpp"
#include <string.h>
#include "../BE201Channels.hpp"
namespace be201 {
inline uint16_t le16(const void *p){const auto *b=(const uint8_t*)p;return uint16_t(uint16_t(b[0])|(uint16_t(b[1])<<8));}
inline uint32_t le32(const void *p){const auto *b=(const uint8_t*)p;return uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);}
// Native iwl_trans_send_cmd DEF_ID converts ordinary group0 commands to group1.
inline void commandHeader(iwl_cmd_header_wide &h,uint8_t opcode,uint8_t group,uint16_t seq,uint16_t bytes){
 memset(&h,0,sizeof(h));h.cmd=opcode;h.group_id=group?group:1;
 auto b=reinterpret_cast<uint8_t*>(&h);b[2]=uint8_t(seq);b[3]=uint8_t(seq>>8);b[4]=uint8_t(bytes);b[5]=uint8_t(bytes>>8);
}
// Native tx.c caps TB0 at IWL_FIRST_TB_SIZE (20); remainder uses TB1.
inline bool commandTfd(iwl_tfh_tfd &t,uint64_t address,unsigned bytes){
 memset(&t,0,sizeof(t));if(!bytes||bytes>4095||address>=(1ULL<<36)||bytes>(1ULL<<36)-address)return false;
 unsigned first=bytes<20?bytes:20;unsigned count=bytes>20?2:1;
 auto put=[](void *dst,uint64_t value,unsigned n){auto b=static_cast<uint8_t*>(dst);for(unsigned i=0;i<n;++i)b[i]=uint8_t(value>>(8*i));};
 put(&t.tbs[0].tb_len,first,2);put(&t.tbs[0].addr,address,8);
 if(count==2){put(&t.tbs[1].tb_len,bytes-first,2);put(&t.tbs[1].addr,address+first,8);}
 put(&t.num_tbs,count,2);return true;
}
struct View {const uint8_t *data;size_t size;};
struct NvmInfo {uint32_t flags,sku,tx,rx,lar,channels;uint16_t version;uint8_t board,addresses;};
// Native fw/api/nvm-reg.h NVM_GET_INFO response v5: 28-byte prefix,115 u32 profiles.
inline bool nvmInfo(View v,NvmInfo &o){
 memset(&o,0,sizeof(o));if(v.size!=488)return false;
 o.flags=le32(v.data);o.version=le16(v.data+4);o.board=v.data[6];o.addresses=v.data[7];o.sku=le32(v.data+8);
 o.tx=le32(v.data+12);o.rx=le32(v.data+16);o.lar=le32(v.data+20);o.channels=le32(v.data+24);
 return !(o.flags&1)&&o.addresses&&o.tx&&o.rx&&!(o.tx&~7U)&&!(o.rx&~7U)&&o.channels&&o.channels<=115;
}
inline bool macAddress(uint32_t a,uint32_t b,uint8_t out[6]){
 out[0]=uint8_t(a>>24);out[1]=uint8_t(a>>16);out[2]=uint8_t(a>>8);out[3]=uint8_t(a);out[4]=uint8_t(b>>8);out[5]=uint8_t(b);
 unsigned any=0;for(unsigned i=0;i<6;++i)any|=out[i];return any&&!(out[0]&1);
}
inline bool passiveScan(be201_scan::iwl_scan_req_umac_v18 &s,View nvm,const uint8_t mac[6],bool associated=false,unsigned selected=0,unsigned dwell=110,bool fragmented=false,bool ebs=false){
 if(ebs && (!associated || selected || dwell!=110))return false;
 if(fragmented && (!associated || selected || dwell!=110))return false;
 if((dwell!=110 && dwell!=220) || (selected && !(be201_airport::nvmLegacyProfile(nvm.data,nvm.size,selected)&1)))return false;
 NvmInfo info;if(!nvmInfo(nvm,info)||!info.channels)return false;
 memset(&s,0,sizeof(s));s.ooc_priority=6;
 auto &p=s.scan_params; p.general_params.flags=0x846; // FORCE_PASSIVE/PASS_ALL/ALL_RX/ITER_COMPLETE
 // Linux mld enables ADAPTIVE_DWELL alongside its adwell parameters.
 // Limit the change to ordinary associated scans; preserve initial/survey ABI.
 if(associated && !selected && dwell==110)p.general_params.flags|=1U<<7;
 p.general_params.active_dwell[0]=10;p.general_params.active_dwell[1]=10;
 p.general_params.passive_dwell[0]=uint8_t(dwell);p.general_params.passive_dwell[1]=uint8_t(dwell);
 p.general_params.adwell_default_2g=2;p.general_params.adwell_default_5g=8;p.general_params.adwell_default_social_chn=10;
 p.general_params.adwell_max_budget=300;p.general_params.scan_priority=6;
 // Linux mld scan.c MILD timing for ordinary associated scans. High-load
 // scans use FRAGMENTED timing and three fragments for passive coverage.
 if(associated){p.general_params.max_out_of_time[0]=dwell==220?240:120;p.general_params.suspend_time[0]=120;}
 if(fragmented){
  p.general_params.flags|=1U<<3; // IWL_UMAC_SCAN_GEN_FLAGS_V2_FRAGMENTED_LMAC1
  p.general_params.max_out_of_time[0]=44;p.general_params.suspend_time[0]=95;
  p.general_params.num_of_fragments[0]=3;
 }
 if(ebs)p.channel_params.flags=0x27|(fragmented?8:0); // EBS/ACCURATE/CACHE_ADD/CHAN_ORDER, optional EBS_FRAG

 for(unsigned index=0;index<be201_airport::LegacyNvmCount;++index){
  unsigned ch=be201_airport::LegacyNvmChannels[index];
  if(selected && ch!=selected)continue;
  if(!(be201_airport::nvmLegacyProfile(nvm.data,nvm.size,ch)&1))continue;
  if(p.channel_params.count>=SCAN_MAX_NUM_CHANS_V4)return false;
  auto &c=p.channel_params.channel_config[p.channel_params.count++];
  c.flags=ch<14?1U<<30:0; // PHY_BAND_24=1, PHY_BAND_5=0; still FORCE_PASSIVE
  c.channel_num=uint8_t(ch);c.v5.iter_count=1;
 }
 if(!p.channel_params.count)return false;
 p.periodic_params.schedule[0].iter_count=1;
 auto &probe=p.probe_params.preq;probe.mac_header.len=26;probe.buf[0]=0x40;memset(probe.buf+4,0xff,6);memcpy(probe.buf+10,mac,6);memset(probe.buf+16,0xff,6);
 return true;
}
static_assert(sizeof(be201_scan::iwl_scan_req_umac_v18)==1948,"pinned scan v18 ABI");
inline void stationMac(be201_mac::iwl_mac_config_cmd &c,const uint8_t mac[6]){
 memset(&c,0,sizeof(c));c.action=1;c.mac_type=5;memcpy(c.local_mld_addr,mac,6);c.filter_flags=12;
 c.nic_not_ack_enabled=1; // captured native unassociated non-MLD station: HE/EHT remain zero until peer capabilities exist
}
static_assert(sizeof(be201_mac::iwl_mac_config_cmd)==56,"pinned MAC config v4 ABI");
inline void stationLink(be201_mac::iwl_link_config_cmd &c,const uint8_t mac[6]){
 memset(&c,0,sizeof(c));c.action=1;c.phy_id=0xff;memcpy(c.local_link_addr,mac,6);
}
inline void auxiliaryQueue(be201_mac::iwl_scd_queue_cfg_cmd &c,uint64_t byteCounts,uint64_t tfds){
 memset(&c,0,sizeof(c));c.u.add.sta_mask=1;c.u.add.tid=8;c.u.add.cb_size=4;c.u.add.bc_dram_addr=byteCounts;c.u.add.tfdq_dram_addr=tfds;
}
static_assert(sizeof(be201_mac::iwl_aux_sta_cmd)==16&&sizeof(be201_mac::iwl_scd_queue_cfg_cmd)==36,"native AUX/queue ABI");
// Match pinned iwl_pcie_txq_alloc_response: exact8bytes,validunusedqueue and pointer.
inline bool queueResponse(View v,uint16_t &qid,uint16_t &flags,uint16_t &pointer){
 if(v.size!=8)return false;qid=le16(v.data);flags=le16(v.data+2);pointer=le16(v.data+4);
 return qid>0&&qid<512&&pointer<128;
}
struct Beacon {uint8_t bssid[6];char ssid[33];uint8_t channel;int8_t rssi;uint8_t security,hidden,dtimPeriod;uint16_t beaconInterval,capabilities;};
inline bool beacon(View v,Beacon &o){
 memset(&o,0,sizeof(o));if(v.size<106)return false;unsigned bytes=le16(v.data);
 if(bytes<42||bytes>v.size-64||(v.data[3]&0x20)||(le32(v.data+12)&3)!=3)return false;
 const uint8_t *frame=v.data+64;uint16_t fc=le16(frame);if((fc&0xfc)!=0x80&&(fc&0xfc)!=0x50)return false;
 memcpy(o.bssid,frame+16,6);if(o.bssid[0]&1)return false;o.channel=v.data[42];
 unsigned ea=v.data[40],eb=v.data[41],energy=!ea?eb:(!eb?ea:(ea<eb?ea:eb));o.rssi=int8_t(energy>127?-127:-int(energy));
 o.beaconInterval=le16(frame+32);o.capabilities=le16(frame+34);o.dtimPeriod=1;
 bool ssidFound=false,privacy=(le16(frame+34)&16)!=0;bytes-=4; // native RX includes FCS
 unsigned pos=36;while(pos<bytes){if(bytes-pos<2)return false;unsigned id=frame[pos],n=frame[pos+1];pos+=2;if(n>bytes-pos)return false;auto data=frame+pos;
  if(id==0){if(n>32)return false;ssidFound=true;unsigned any=0;for(unsigned i=0;i<n;++i)any|=data[i];o.hidden=!any;
   if(any)for(unsigned i=0;i<n;++i)o.ssid[i]=(data[i]>=32&&data[i]<127)?char(data[i]):'?';}
  if(id==5&&n>=4)o.dtimPeriod=data[1]?data[1]:1;
  if(id==48){if(n<10||le16(data)!=1)return false;o.security|=2;unsigned k=8,count=le16(data+6);if(count>(n-k)/4)return false;k+=count*4;if(n-k<2)return false;count=le16(data+k);k+=2;if(count>(n-k)/4)return false;
   for(unsigned i=0;i<count;++i){auto suite=data+k+4*i;if(suite[0]==0&&suite[1]==15&&suite[2]==172){if(suite[3]==2||suite[3]==6)o.security|=8;if(suite[3]==8||suite[3]==9)o.security|=16;if(suite[3]==1||suite[3]==5||suite[3]==12)o.security|=32;}}}
  if(id==221&&n>=4&&data[0]==0&&data[1]==80&&data[2]==242&&data[3]==1)o.security|=4;
  pos+=n;}
 if(privacy&&!(o.security&6))o.security|=1;return ssidFound;
}
inline const char *securityName(uint8_t s){if(s&16)return(s&8)?"WPA2/WPA3":"WPA3";if(s&32)return"WPA-Enterprise";if(s&2)return(s&4)?"WPA1/WPA2":"WPA2";if(s&4)return"WPA1";if(s&1)return"WEP";return"OPEN";}
inline void stationPhy(be201_mac::iwl_phy_context_cmd &c){memset(&c,0,sizeof(c));c.action=1;c.ci.channel=1;c.ci.band=1;c.secondary_ctrl_chnl_loc=4;}
inline void bindStationLink(be201_mac::iwl_link_config_cmd &c,const uint8_t mac[6],bool active){
 stationLink(c,mac);c.action=2;c.phy_id=0;c.active=active?1:0;c.modify_mask=active?1:2;c.cck_rates=15;c.ofdm_rates=21;
 c.qos_flags=2;c.bi=100;
 for(unsigned i=0;i<4;++i){c.ac[i].cw_min=15;c.ac[i].cw_max=1023;c.ac[i].aifsn=2;c.ac[i].fifos_mask=uint8_t(1U<<i);}
 // Match actual unassociated Linux bind/activate payloads; DTIM remains zero.
}
static_assert(sizeof(be201_mac::iwl_phy_context_cmd)==32,"native PHY context ABI");
inline void activationProfile(be201_mac::iwl_link_config_cmd &c,unsigned profile,const Beacon *ap){
 if(profile>=1)for(unsigned i=0;i<4;++i){c.ac[i].cw_min=15;c.ac[i].cw_max=1023;c.ac[i].aifsn=2;c.ac[i].fifos_mask=uint8_t(1U<<i);}
 if(profile>=2&&ap){c.bi=ap->beaconInterval;c.dtim_interval=uint32_t(ap->beaconInterval)*ap->dtimPeriod;c.short_slot=(ap->capabilities&1024)?1:0;c.cck_short_preamble=(ap->capabilities&32)?1:0;}
}
struct Firmware {View sections[3][64];unsigned counts[3];View iml,pnvm;uint32_t major,minor;bool fragmented;uint8_t aliveVersion;};
inline bool parseFirmware(View image,Firmware &out){
 memset(&out,0,sizeof(out)); if(image.size<88||le32(image.data)||le32(image.data+4)!=0x0a4c5749)return false;
 size_t pos=88;unsigned group=0;bool version=false;
 while(pos<image.size){
  if(image.size-pos<8)return false;uint32_t type=le32(image.data+pos),len=le32(image.data+pos+4);pos+=8;
  size_t padded=(size_t(len)+3)&~size_t(3);if(padded>image.size-pos)return false;const uint8_t *data=image.data+pos;
  if(type==19){
   if(len<4)return false;uint32_t address=le32(data);
   if(address==0xffffcccc||address==0xaaaabbbb){
    if(group>=2||address!=(group==0?0xffffccccU:0xaaaabbbbU)||len!=8||le32(data+4))return false;++group;
   }else {if(len<=4||len-4>32768||out.counts[group]>=64)return false;out.sections[group][out.counts[group]++]={data+4,len-4};}
  }else if(type==52){if(out.iml.data||!len)return false;out.iml={data,len};}
  else if(type==74){if(out.pnvm.data)return false;out.pnvm={data,len};}
  else if(type==36){if(len!=12||version)return false;version=true;out.major=le32(data);out.minor=le32(data+4);}
  else if(type==30){if(len!=8)return false;if(le32(data)==1)out.fragmented=bool(le32(data+4)&1);}
  else if(type==48){if(len%4)return false;for(unsigned i=0;i<len;i+=4)if(data[i]==1&&data[i+1]==0)out.aliveVersion=data[i+3];}
  pos+=padded;
 }
 return version&&group==2&&out.iml.data&&out.counts[0]&&out.counts[1]&&out.counts[2];
}
struct Pnvm {View chunks[64];unsigned count;uint32_t version;bool hardware;};
inline bool selectPnvm(View image,const uint32_t sku[3],uint16_t mac,uint16_t rf,Pnvm &out){
 memset(&out,0,sizeof(out));size_t pos=0;bool selected=false;
 while(pos<image.size){if(image.size-pos<8)return false;uint32_t type=le32(image.data+pos),len=le32(image.data+pos+4);pos+=8;
  size_t padded=(size_t(len)+3)&~size_t(3);if(padded>image.size-pos)return false;const uint8_t *data=image.data+pos;
  if(type==64){if(selected)break;if(len<12)return false;selected=le32(data)==sku[0]&&le32(data+4)==sku[1]&&le32(data+8)==sku[2];}
  else if(selected&&type==58){if(len<4)return false;out.hardware=out.hardware||(le16(data)==mac&&le16(data+2)==rf);}
  else if(selected&&type==62){if(len<4)return false;out.version=le32(data);}
  else if(selected&&(type==19||type==7)){
   size_t prefix=type==19?4:8;if(len<=prefix)return false;
   if(type==19&&le32(data)==0xddddeeee){pos+=padded;continue;}
   if(type==7&&le32(data+4)!=len-prefix)return false;
   if(out.count>=64)return false;out.chunks[out.count++]={data+prefix,len-prefix};
  }
  pos+=padded;
 }
 return selected&&out.hardware&&out.count;
}
inline bool completion(const iwl_rx_completion_desc_bz &cd,unsigned slots,unsigned &index){
 unsigned id=le16(&cd.rbid);if(!id||id>slots||(cd.flags&1))return false;index=id-1;return true;
}
inline bool alive(View payload,iwl_alive_ntf &out){
 if(payload.size!=sizeof(out))return false;memcpy(&out,payload.data,sizeof(out));return le16(&out.status)==0xcafe;
}
inline void scratch(iwl_prph_scratch &s,uint16_t mac,uint32_t step0,uint32_t step1){
 memset(&s,0,sizeof(s));s.ctrl_cfg.version.mac_id=mac;s.ctrl_cfg.version.size=sizeof(s)/4;
 s.ctrl_cfg.control.control_flags=(1U<<16)|(1U<<17)|0xc0000;
 s.ctrl_cfg.step_cfg.mbx_addr_0=step0;s.ctrl_cfg.step_cfg.mbx_addr_1=step1;
}
constexpr size_t scratchDmaSpan=offsetof(iwl_prph_scratch,dram)+sizeof(iwl_context_info_dram_nonfseq);
struct Lifetime {
 bool live=false,verified=false;unsigned allocations=0;
 void allocate(){++allocations;}void start(){live=true;verified=false;}
 bool stop(bool masterAck,bool pciOff,bool reset,bool cleared){verified=masterAck&&pciOff&&reset&&cleared;if(verified)live=false;return verified;}
 bool release(){if(live)return false;allocations=0;return true;}
 bool retry()const{return verified&&!live&&!allocations;}
};
static_assert(sizeof(iwl_context_info_v2)==104,"native context ABI");
static_assert(sizeof(iwl_prph_scratch)==1724&&scratchDmaSpan==1660,"full header size differs from DMA span");
static_assert(offsetof(iwl_prph_scratch_ctrl_cfg,step_cfg)==76,"STEP ABI");
static_assert(sizeof(iwl_rx_transfer_desc)==16&&sizeof(iwl_rx_completion_desc_bz)==4,"BZ RX ABI");
static_assert(sizeof(iwl_tfh_tfd)==256&&offsetof(iwl_tfh_tfd,tbs)==2,"TX ABI");
static_assert(sizeof(iwl_alive_ntf)==152&&offsetof(iwl_alive_ntf,sku_id)==116,"ALIVE8 ABI");
}

namespace be201 {
inline void peerStation(be201_mac::iwl_sta_cfg_cmd &c,const uint8_t ap[6]){
 memset(&c,0,sizeof(c));c.sta_id=1;c.link_mask=1;c.mfp=1;
 memcpy(c.peer_mld_address,ap,6);memcpy(c.peer_link_address,ap,6);
}
inline void peerQueue(be201_mac::iwl_scd_queue_cfg_cmd &c,uint64_t bc,uint64_t tfds){
 auxiliaryQueue(c,bc,tfds);c.u.add.sta_mask=2;c.u.add.tid=15;
}
inline void sessionProtection(be201_mac::iwl_session_prot_cmd &c){memset(&c,0,sizeof(c));c.action=1;c.duration_tu=878;}
static_assert(sizeof(be201_mac::iwl_sta_cfg_cmd)==112,"firmware STA_CONFIG v3 ABI");
static_assert(sizeof(be201_mac::iwl_session_prot_cmd)==24,"firmware SESSION v2 ABI");
}

namespace be201 {
inline bool authenticationCommand(uint8_t *out,size_t size,uint16_t queue,const uint8_t local[6],const uint8_t ap[6]){
 if(size<70||!queue||queue>255)return false;
 memset(out,0,70);out[0]=0x1c;out[3]=uint8_t(queue);out[4]=30;out[6]=6;out[9]=12;
 out[32]=0xb0;memcpy(out+36,ap,6);memcpy(out+42,local,6);memcpy(out+48,ap,6);out[66]=1;return true;
}
inline bool authenticationTfd(iwl_tfh_tfd &t,uint64_t address){
 if(address>((1ULL<<36)-70)||!commandTfd(t,address,56))return false;
 t.num_tbs=3;t.tbs[2].tb_len=6;t.tbs[2].addr=address+64;return true;
}
struct AuthResponse {uint16_t algorithm,transaction,status;};
inline bool authenticationResponse(View v,const uint8_t local[6],const uint8_t ap[6],AuthResponse &out){
 if(v.size<98)return false;unsigned bytes=le16(v.data);
 if(bytes<34||bytes>v.size-64||(v.data[3]&0x20)||(le32(v.data+12)&3)!=3)return false;
 auto frame=v.data+64;if((le16(frame)&0xfc)!=0xb0||memcmp(frame+4,local,6)||memcmp(frame+10,ap,6)||memcmp(frame+16,ap,6))return false;
 out.algorithm=le16(frame+24);out.transaction=le16(frame+26);out.status=le16(frame+28);
 return out.algorithm==0&&out.transaction==2;
}
struct AuthTxResponse {uint16_t status,queue;uint32_t ssn,rate;uint8_t retries;};
inline bool authenticationTxResponse(View v,uint16_t queue,AuthTxResponse &out){
 if(v.size<48||v.data[0]!=1||le16(v.data+36)!=queue)return false;
 out.status=le16(v.data+40);out.queue=queue;out.ssn=le32(v.data+44)&65535;out.rate=le32(v.data+4);out.retries=v.data[3];return true;
}
}

namespace be201 {
inline void managementRate(uint8_t *command,bool fixedRate){if(fixedRate){command[6]=3;command[20]=0;command[21]=0x40;command[22]=command[23]=0;}}
inline unsigned associationCommand(uint8_t *out,size_t capacity,uint16_t queue,const uint8_t local[6],const uint8_t ap[6],const char *ssid,bool fixedRate){
 size_t ssidSize=strlen(ssid);if(!ssidSize||ssidSize>32||capacity<160||!authenticationCommand(out,capacity,queue,local,ap))return 0;
 out[2]=1;out[32]=0;out[54]=16;memset(out+64,0,96);unsigned n=64;
 // ESS, privacy, short preamble/slot; listen interval10. Legacy20MHz WPA2/CCMP/PSK.
 out[n++]=0x31;out[n++]=4;out[n++]=10;out[n++]=0;
 out[n++]=0;out[n++]=uint8_t(ssidSize);memcpy(out+n,ssid,ssidSize);n+=unsigned(ssidSize);
 const uint8_t rates[]={1,8,0x82,0x84,0x8b,0x96,0x24,0x30,0x48,0x6c,50,4,0x0c,0x12,0x18,0x60};memcpy(out+n,rates,sizeof(rates));n+=sizeof(rates);
 const uint8_t rsn[]={48,20,1,0,0,15,172,4,1,0,0,15,172,4,1,0,0,15,172,2,0,0};memcpy(out+n,rsn,sizeof(rsn));n+=sizeof(rsn);
 unsigned frameSize=24+n-64;out[4]=uint8_t(frameSize);out[5]=uint8_t(frameSize>>8);managementRate(out,fixedRate);return n-64;
}
inline bool managementTfd(iwl_tfh_tfd &t,uint64_t address,unsigned bodySize){
 if(!bodySize||bodySize>512||address>((1ULL<<36)-64-bodySize)||(address&4095)+64+bodySize>4096||!commandTfd(t,address,56))return false;
 t.num_tbs=3;t.tbs[2].tb_len=uint16_t(bodySize);t.tbs[2].addr=address+64;return true;
}
struct AssociationResponse {uint16_t status,aid;};
inline bool associationResponse(View v,const uint8_t local[6],const uint8_t ap[6],AssociationResponse &out){
 if(v.size<98)return false;unsigned bytes=le16(v.data);
 if(bytes<34||bytes>v.size-64||(v.data[3]&0x20)||(le32(v.data+12)&3)!=3)return false;
 auto frame=v.data+64;if((le16(frame)&0xfc)!=0x10||memcmp(frame+4,local,6)||memcmp(frame+10,ap,6)||memcmp(frame+16,ap,6))return false;
 out.status=le16(frame+26);out.aid=le16(frame+28)&0x3fff;return out.status!=0||(out.aid>0&&out.aid<=2007);
}
struct EapolKey {uint16_t info,keyLength,dataLength;uint64_t replay;bool message1;};
inline bool eapolKey(View v,const uint8_t local[6],const uint8_t ap[6],EapolKey &out){
 if(v.size<64+24+8+4+95)return false;unsigned bytes=le16(v.data);
 if(bytes>v.size-64||bytes<24+8+4+95||(le32(v.data+12)&3)!=3)return false;
 auto frame=v.data+64;uint16_t fc=le16(frame);if((fc&12)!=8||(fc&0x4300)!=0x0200||memcmp(frame+4,local,6)||memcmp(frame+10,ap,6))return false;
 unsigned hdr=24+((fc&128)?2:0)+((v.data[3]&0x20)?2:0);if(bytes< hdr+8+4+95)return false;
 const uint8_t snap[]={0xaa,0xaa,3,0,0,0,0x88,0x8e};if(memcmp(frame+hdr,snap,8))return false;
 auto e=frame+hdr+8;auto be16=[](const uint8_t *p){return uint16_t((uint16_t(p[0])<<8)|p[1]);};
 unsigned size=be16(e+2);if(e[0]<1||e[0]>3||e[1]!=3||size<95||size>bytes-hdr-8-4)return false;auto key=e+4;if(key[0]!=2)return false;
 out.info=be16(key+1);out.keyLength=be16(key+3);out.dataLength=be16(key+93);if(out.dataLength>size-95)return false;
 out.replay=0;for(unsigned i=0;i<8;++i)out.replay=(out.replay<<8)|key[5+i];
 out.message1=(out.info&(8|64|128|256|1024|2048))==(8|128);return true;
}
}

namespace be201 {
inline void dataQueue(be201_mac::iwl_scd_queue_cfg_cmd &c,uint64_t bc,uint64_t tfds){peerQueue(c,bc,tfds);c.u.add.tid=0;}
inline bool eapolStartCommand(uint8_t *out,size_t capacity,uint16_t queue,const uint8_t local[6],const uint8_t ap[6],bool fixedRate){
 if(capacity<76||!authenticationCommand(out,capacity,queue,local,ap))return false;
 out[4]=36;out[32]=8;out[33]=1;out[54]=32;
 const uint8_t body[]={0xaa,0xaa,3,0,0,0,0x88,0x8e,2,1,0,0};memcpy(out+64,body,sizeof(body));managementRate(out,fixedRate);return true;
}
}

namespace be201 {
inline bool apRsn(View v,const uint8_t ap[6],View &out){
 if(v.size<104)return false;unsigned bytes=le16(v.data);auto frame=v.data+64;
 if(bytes<40||bytes>v.size-64||(le32(v.data+12)&3)!=3||memcmp(frame+16,ap,6)||((le16(frame)&0xfc)!=0x80&&(le16(frame)&0xfc)!=0x50))return false;
 for(unsigned pos=36;pos<bytes-4;){if(bytes-4-pos<2)return false;unsigned length=frame[pos+1];if(length>bytes-4-pos-2)return false;if(frame[pos]==48){if(length<20||length+2>128)return false;out={frame+pos,length+2};return true;}pos+=2+length;}return false;
}
inline bool eapolView(View v,const uint8_t local[6],const uint8_t ap[6],View &out){EapolKey key;if(!eapolKey(v,local,ap,key))return false;auto frame=v.data+64;unsigned hdr=24+((le16(frame)&128)?2:0)+((v.data[3]&32)?2:0);auto packet=frame+hdr+8;unsigned length=(unsigned(packet[2])<<8)|packet[3];if(length+4>512)return false;out={packet,length+4};return true;}
inline bool eapolCommand(uint8_t *out,size_t capacity,uint16_t queue,uint16_t index,const uint8_t local[6],const uint8_t ap[6],View packet,bool fixedRate){
 if(packet.size<99||packet.size>512||capacity<64+8+packet.size||index>127||!eapolStartCommand(out,capacity,queue,local,ap,fixedRate))return false;
 out[2]=uint8_t(index);uint16_t length=uint16_t(24+8+packet.size);out[4]=uint8_t(length);out[5]=uint8_t(length>>8);uint16_t sc=uint16_t((index+2)<<4);out[54]=uint8_t(sc);out[55]=uint8_t(sc>>8);memcpy(out+72,packet.data,packet.size);return true;
}
inline void installKey(be201_mac::iwl_sec_key_cmd &c,const uint8_t material[41],bool group){memset(&c,0,sizeof(c));c.action=1;c.u.add.sta_mask=2;c.u.add.key_id=group?material[32]:0;c.u.add.key_flags=group?0x4a:2;memcpy(c.u.add.key,material+(group?16:0),16);if(group)memcpy(&c.u.add.rx_seq,material+33,8);}
static_assert(sizeof(be201_mac::iwl_sec_key_cmd)==80,"native SEC_KEY_CMD v1 ABI");
}

#include "be201_network.hpp"

#include "be201_rings.hpp"

#include "be201_tlc.hpp"
#include "be201_mac_power.hpp"

#include "be201_active_scan.hpp"
