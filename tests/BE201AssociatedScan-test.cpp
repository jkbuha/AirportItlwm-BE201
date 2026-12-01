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
 // Associated ordinary scans add adaptive dwell and verified timing words.
 a.flags|=1U<<7;a.max_out_of_time[0]=120;a.suspend_time[0]=120;
 assert(!memcmp(&foreground,&connected,sizeof foreground));
 assert(connected.scan_params.channel_params.count==50);
 assert(b.flags==0x8c6&&!b.num_of_fragments[0]);
 be201_scan::iwl_scan_req_umac_v18 fragmented{};
 assert(be201::passiveScan(fragmented,{nvm,sizeof nvm},mac,true,0,110,true));
 auto &f=fragmented.scan_params.general_params;
 assert(f.flags==0x8ce && f.max_out_of_time[0]==44 && f.suspend_time[0]==95 && f.num_of_fragments[0]==3);
 assert(f.passive_dwell[0]==110 && !f.num_of_fragments[1]);
 // Exactly the Linux fragmented flag/timing/coverage fields may differ.
 auto normalized=fragmented;auto &g=normalized.scan_params.general_params;
 g.flags&=~(1U<<3);g.max_out_of_time[0]=120;g.suspend_time[0]=120;g.num_of_fragments[0]=0;
 assert(!memcmp(&normalized,&connected,sizeof connected));
 assert(!be201::passiveScan(fragmented,{nvm,sizeof nvm},mac,false,0,110,true));
 assert(!be201::passiveScan(fragmented,{nvm,sizeof nvm},mac,true,124,110,true));
 assert(!be201::passiveScan(fragmented,{nvm,sizeof nvm},mac,true,0,220,true));
 nvm[0]=1;assert(!be201::passiveScan(connected,{nvm,sizeof nvm},mac,true));
 puts("Connected scans return home between passive dwells; unassociated payload/channel/DFS/fragmentation policy unchanged");
}
