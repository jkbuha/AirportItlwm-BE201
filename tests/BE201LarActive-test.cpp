#include "itlwm/hal_iwx/be201_native/be201_wire.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace be201;
static void put(void *p,unsigned v,unsigned bytes=4){auto b=static_cast<uint8_t*>(p);for(unsigned i=0;i<bytes;++i)b[i]=uint8_t(v>>(8*i));}
int main(){
 std::vector<uint8_t> image(104);put(image.data()+88,30);put(image.data()+92,8);put(image.data()+100,2);
 assert(firmwareLarSupported({image.data(),image.size()}));
 for(size_t size=88;size<image.size();++size)assert(!firmwareLarSupported({image.data(),size}));
 auto bad=image;bad.push_back(0);assert(!firmwareLarSupported({bad.data(),bad.size()}));
 bad=image;put(bad.data()+92,4);assert(!firmwareLarSupported({bad.data(),bad.size()}));
 bad=image;put(bad.data()+96,1);assert(!firmwareLarSupported({bad.data(),bad.size()}));
 bad=image;put(bad.data()+100,0);assert(!firmwareLarSupported({bad.data(),bad.size()}));
 uint8_t nvm[488]{};nvm[7]=1;nvm[8]=3;nvm[12]=nvm[16]=3;nvm[20]=1;nvm[24]=110;
 const unsigned ch=36,idx=be201_airport::legacyNvmIndex(ch);
 // Observed9350 NVM UNII1 profile0xf61: valid20/40/80, static ACTIVE clear.
 put(nvm+28+4*idx,0xf61);
 std::vector<uint8_t> reply(24+110*4);put(reply.data()+4,0x4742,2);reply[16]=5;reply[20]=110;
 put(reply.data()+24+4*idx,9);
 ScanRegulatory reg;assert(reg.load({reply.data(),reply.size()},9));
 assert(!reg.permits({nvm,sizeof nvm},ch));
 assert(reg.permits({nvm,sizeof nvm},ch,true));
 assert(reg.activeCount({nvm,sizeof nvm},true,true)==1);
 assert(nvmLarEnabled({nvm,sizeof nvm},true));
 // Both independent LAR gates, the current domain, NVM validity and DFS
 // exclusion remain mandatory. No static-bit override in non-LAR operation.
 for(unsigned lar:{0U,2U,0xffffffffU}){put(nvm+20,lar);assert(!reg.permits({nvm,sizeof nvm},ch,true));}
 put(nvm+20,1);
 for(unsigned current:{0U,1U,8U,25U}){
  put(reply.data()+24+4*idx,current);assert(reg.load({reply.data(),reply.size()},9));
  assert(!reg.permits({nvm,sizeof nvm},ch,true));
 }
 put(reply.data()+24+4*idx,9);assert(reg.load({reply.data(),reply.size()},9));
 for(unsigned hardware:{0U,0xf60U,0xf71U}){
  put(nvm+28+4*idx,hardware);assert(!reg.permits({nvm,sizeof nvm},ch,true));
 }
 put(nvm+28+4*idx,0xf61);nvm[0]=1;assert(!reg.permits({nvm,sizeof nvm},ch,true));nvm[0]=0;
 nvm[24]=115;assert(!reg.permits({nvm,sizeof nvm},ch,true));nvm[24]=110;
 const uint8_t mac[6]={2,0,1,2,3,4};be201_scan::iwl_scan_req_umac_v18 passive{},active{};
 assert(passiveScan(passive,{nvm,sizeof nvm},mac,true,0,110,true));active=passive;
 assert(enableActiveScan(active,{nvm,sizeof nvm},mac,reg,true,true)==1);
 assert(active.scan_params.channel_params.count==1);
 assert(active.scan_params.channel_params.channel_config[0].channel_num==36);
 assert(active.scan_params.channel_params.channel_config[0].flags&1U);
 auto same=active;same.scan_params.general_params.flags=passive.scan_params.general_params.flags;
 same.scan_params.probe_params=passive.scan_params.probe_params;
 same.scan_params.channel_params.channel_config[0].flags&=~1U;
 assert(!memcmp(&same,&passive,sizeof same));
 reg.reset();assert(!reg.permits({nvm,sizeof nvm},ch,true));
 puts("LAR active probes: real static-passive5GHz profile, independent gates, firmware NO_IR/DFS, malformed TLVs and unchanged scan timing passed");
}
