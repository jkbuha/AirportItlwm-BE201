#include "itlwm/hal_iwx/be201_native/be201_wire.hpp"
#include <cassert>
#include <cstdio>
int main(){
 uint8_t nvm[488]{};nvm[7]=1;nvm[8]=3;nvm[12]=3;nvm[16]=3;nvm[24]=110;
 for(unsigned i=0;i<115;++i)nvm[28+4*i]=1;
 const uint8_t mac[6]={2,0,0,0,0,1};
 be201_scan::iwl_scan_req_umac_v18 foreground{},connected{};
 assert(be201::passiveScan(foreground,{nvm,sizeof nvm},mac));
 assert(be201::passiveScan(connected,{nvm,sizeof nvm},mac,true));
 auto &a=foreground.scan_params.general_params;auto &b=connected.scan_params.general_params;
 assert(!a.max_out_of_time[0]&&!a.suspend_time[0]);
 assert(b.max_out_of_time[0]==120&&b.suspend_time[0]==120);
 assert(b.passive_dwell[0]<=b.max_out_of_time[0]);
 // The only firmware-payload differences are the verified timing words.
 a.max_out_of_time[0]=120;a.suspend_time[0]=120;
 assert(!memcmp(&foreground,&connected,sizeof foreground));
 assert(connected.scan_params.channel_params.count==50);
 assert(b.flags==0x846&&!b.num_of_fragments[0]);
 nvm[0]=1;assert(!be201::passiveScan(connected,{nvm,sizeof nvm},mac,true));
 puts("Connected scans return home between passive dwells; unassociated payload/channel/DFS/fragmentation policy unchanged");
}
