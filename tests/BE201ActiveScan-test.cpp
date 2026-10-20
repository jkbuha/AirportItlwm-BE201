#include "itlwm/hal_iwx/be201_native/be201_wire.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace be201;
static void put(void *p,unsigned value,unsigned bytes){auto out=static_cast<uint8_t*>(p);for(unsigned i=0;i<bytes;++i)out[i]=uint8_t(value>>(8*i));}
int main(){
 uint8_t nvm[488]{};nvm[7]=1;nvm[8]=3;nvm[12]=3;nvm[16]=3;nvm[24]=110;
 for(unsigned i=0;i<110;++i)put(nvm+28+4*i,9,4);
 std::vector<uint8_t> reply(24+110*4);put(reply.data()+4,0x4742,2);reply[16]=16;put(reply.data()+20,110,4);
 for(unsigned i=0;i<110;++i)put(reply.data()+24+4*i,9,4);
 auto index=[](unsigned ch){return be201_airport::legacyNvmIndex(ch);};
 // Hardware permits36 but current firmware says NO_IR; hardware forbids40;
 // channel108 is DFS in both. These must never get a probe SSID bit.
 put(reply.data()+24+4*index(36),1,4);put(nvm+28+4*index(40),1,4);
 put(reply.data()+24+4*index(108),25,4);put(nvm+28+4*index(108),25,4);
 ScanRegulatory reg;assert(reg.load({reply.data(),reply.size()},9));
 assert(reg.mcc==0x4742 && reg.count==110 && reg.source==16);
 assert(reg.permits({nvm,sizeof nvm},1));assert(!reg.permits({nvm,sizeof nvm},36));
 assert(!reg.permits({nvm,sizeof nvm},40));assert(!reg.permits({nvm,sizeof nvm},108));
 const uint8_t mac[6]={2,0,1,2,3,4};be201_scan::iwl_scan_req_umac_v18 passive{},active{};
 assert(passiveScan(passive,{nvm,sizeof nvm},mac,true,0,110,true));active=passive;
 unsigned enabled=enableActiveScan(active,{nvm,sizeof nvm},mac,reg,true);
 assert(enabled==47 && enabled==reg.activeCount({nvm,sizeof nvm}));
 assert(active.scan_params.general_params.flags==0xce);
 for(unsigned i=0;i<active.scan_params.channel_params.count;++i){auto &ch=active.scan_params.channel_params.channel_config[i];
  assert(bool(ch.flags&1)==reg.permits({nvm,sizeof nvm},ch.channel_num));
  assert((ch.flags&~1U)==passive.scan_params.channel_params.channel_config[i].flags);
 }
 auto &probe=active.scan_params.probe_params.preq;
 assert(probe.mac_header.offset==0 && probe.mac_header.len==26 && probe.buf[0]==0x40);
 assert(!memcmp(probe.buf+10,mac,6));for(unsigned i=0;i<6;++i)assert(probe.buf[4+i]==255 && probe.buf[16+i]==255);
 assert(probe.buf[24]==0 && probe.buf[25]==0 && probe.band_data[0].offset==26);
 for(unsigned band=0;band<2;++band){unsigned start=probe.band_data[band].offset,end=start+probe.band_data[band].len;
  assert(end<=sizeof probe.buf);unsigned rates=0;
  for(unsigned p=start;p<end;){assert(end-p>=2);unsigned len=probe.buf[p+1];assert(len && p+2+len<=end);
   assert(probe.buf[p]==1 || probe.buf[p]==50);if(probe.buf[p]==1)assert(len<=8);rates+=len;p+=2+len;
  }assert(rates==(band?8U:12U));
 }
 assert(!probe.band_data[2].len && !probe.common_data.len);
 // Exactly flags, SSID selection bits and probe template differ; no timing,
 // regulatory, channel-order, fragmentation or coverage changes.
 auto normalized=active;normalized.scan_params.general_params.flags=passive.scan_params.general_params.flags;
 normalized.scan_params.probe_params=passive.scan_params.probe_params;
 for(unsigned i=0;i<normalized.scan_params.channel_params.count;++i)normalized.scan_params.channel_params.channel_config[i].flags&=~1U;
 assert(!memcmp(&normalized,&passive,sizeof passive));
 for(bool connected:{false,true})for(unsigned selected:{0U,124U})for(unsigned dwell:{110U,220U}){
  if(connected && !selected && dwell==110)continue;
  be201_scan::iwl_scan_req_umac_v18 x;assert(passiveScan(x,{nvm,sizeof nvm},mac,connected,selected,dwell));auto original=x;
  assert(!enableActiveScan(x,{nvm,sizeof nvm},mac,reg,connected));assert(!memcmp(&x,&original,sizeof x));
 }
 auto unchanged=passive;ScanRegulatory empty;assert(!enableActiveScan(unchanged,{nvm,sizeof nvm},mac,empty,true));assert(!memcmp(&unchanged,&passive,sizeof passive));
 // Unsupported response ABI, truncated/oversized arrays, uninitialized source,
 // invalid/placeholder MCC and rejected status clear all previous permission.
 for(unsigned version:{0U,8U,10U})assert(!reg.load({reply.data(),reply.size()},version)&&!reg.valid);
 for(size_t size=0;size<reply.size();++size)assert(!reg.load({reply.data(),size},9)&&!reg.valid);
 auto bad=reply;bad.push_back(0);assert(!reg.load({bad.data(),bad.size()},9));
 for(unsigned count:{0U,51U,109U,116U,0xffffffffU}){bad=reply;put(bad.data()+20,count,4);assert(!reg.load({bad.data(),bad.size()},9));}
 for(unsigned status=2;status<10;++status){bad=reply;put(bad.data(),status,4);assert(!reg.load({bad.data(),bad.size()},9));}
 for(unsigned country:{0U,0x5a5aU,0x6762U,0x4720U}){bad=reply;put(bad.data()+4,country,2);assert(!reg.load({bad.data(),bad.size()},9));}
 for(unsigned source:{6U,8U,17U,255U}){bad=reply;bad[16]=source;assert(!reg.load({bad.data(),bad.size()},9));}
 assert(reg.load({reply.data(),reply.size()},9));nvm[24]=115;assert(!reg.permits({nvm,sizeof nvm},1));nvm[24]=110;
 reg.reset();assert(!reg.valid && !reg.activeCount({nvm,sizeof nvm}));
 puts("Actual mixed scan wire: firmware/NVM intersection, DFS/NO_IR, exact probe IEs, passive fallback, ABI bounds and invalidation passed");
}
