#include "itlwm/hal_iwx/be201_native/be201_wire.hpp"
#include "itlwm/hal_iwx/BE201NativeBss.hpp"
#include <cassert>
#include <cstdio>
using namespace be201_airport;
int main(){
 uint8_t nvm[488]{};nvm[7]=1;nvm[8]=3;nvm[12]=3;nvm[16]=3;nvm[24]=110;
 for(unsigned i=0;i<115;++i)nvm[28+4*i]=1;
 const uint8_t mac[6]={2,0,0,0,0,1};be201_scan::iwl_scan_req_umac_v18 scan{};
 assert(be201::passiveScan(scan,{nvm,sizeof(nvm)},mac));assert(scan.scan_params.channel_params.count==50);
 unsigned low=0,high=0;bool found108=false;
 for(unsigned i=0;i<scan.scan_params.channel_params.count;++i){auto &c=scan.scan_params.channel_params.channel_config[i];
  assert(c.channel_num!=14 && c.v5.iter_count==1);assert((c.flags>>30)==(c.channel_num<14 ? 1U:0U));
  if(c.channel_num<14)++low;else ++high;if(c.channel_num==108)found108=true;
 }
 assert(low==13 && high==37 && found108);assert(scan.scan_params.general_params.flags==0x846);
 assert(legacyNvmIndex(36)==14 && legacyNvmIndex(108)==32 && legacyNvmIndex(181)==50);
 assert(!legacyChannel(14) && !legacyChannel(35) && !legacyChannel(182));
 nvm[8]=1;assert(be201::passiveScan(scan,{nvm,sizeof(nvm)},mac));assert(scan.scan_params.channel_params.count==13);
 nvm[8]=3;nvm[24]=39;assert(be201::passiveScan(scan,{nvm,sizeof(nvm)},mac));assert(scan.scan_params.channel_params.count==13);
 nvm[24]=115;nvm[28+4*32]=0;assert(!nvmLegacyProfile(nvm,sizeof(nvm),108));
 assert(be201::passiveScan(scan,{nvm,sizeof(nvm)},mac));assert(scan.scan_params.channel_params.count==49);
 assert(!nvmLegacyProfile(nvm,sizeof(nvm)-1,36));nvm[0]=1;assert(!be201::passiveScan(scan,{nvm,sizeof(nvm)},mac));nvm[0]=0;
 Bss bss{{2,0,0,0,0,1},{2,0,0,0,0,2},108,0,100,3,0xff0,0x150,true,true};
 be201_mac::iwl_phy_context_cmd phyCmd;assert(phy(phyCmd,bss,false));assert(phyCmd.ci.band==0 && phyCmd.ci.channel==108);
 bss.legacyRates=0xfff;assert(!bss.valid());
 puts("PASS dual-band NVM map/scan: exact 14+37 prefix, SKU/count/valid-bit gates, no ch14/6GHz alias, passive band encoding and 5GHz PHY");
}
