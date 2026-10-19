#include <cassert>
#include <cstring>
#include <cstdio>
#include "itlwm/hal_iwx/BE201ScanSurvey.hpp"
#include "itlwm/hal_iwx/be201_native/be201_wire.hpp"
int main(){
 BE201ScanSurvey s;unsigned char p[5000]{};p[42]=124;p[64]=0x80;
 s.observe(p,sizeof p,true);assert(!s.raw[124]);s.reset(124,false);
 s.observe(nullptr,999,true);s.observe(p,87,true);assert(!s.count);
 p[42]=1;s.observe(p,88,true);assert(s.raw[1]==1&&s.valid[1]==1&&s.beacons[1]==1&&!s.count);
 p[42]=124;p[64]=8;s.observe(p,88,true);assert(s.raw[124]==1&&!s.beacons[124]&&!s.count);
 p[64]=0x80;for(unsigned n=0;n<9;++n){p[65]=n;s.observe(p,sizeof p,n%2==0);}
 assert(s.count==4&&s.raw[124]==10&&s.valid[124]==6&&s.beacons[124]==9);
 for(unsigned n=0;n<4;++n){assert(s.samples[n].bytes==sizeof p&&s.samples[n].record[65]==n);assert(s.samples[n].record[4095]==p[4095]);}
 s.stop();s.observe(p,88,true);assert(!s.enabled&&!s.channel&&!s.longDwell&&s.raw[124]==10);
 s.reset(0,true);assert(!s.count&&!s.raw[124]&&!s.samples[0].bytes&&s.longDwell);s.observe(p,88,true);assert(s.count==1);
 unsigned char nvm[488]{};nvm[7]=1;nvm[8]=3;nvm[12]=3;nvm[16]=3;nvm[24]=110;
 for(unsigned i=0;i<115;++i)nvm[28+4*i]=1;
 const unsigned char mac[]={2,0,0,0,0,1};be201_scan::iwl_scan_req_umac_v18 a{},b{};
 assert(be201::passiveScan(a,{nvm,sizeof nvm},mac,true));assert(be201::passiveScan(b,{nvm,sizeof nvm},mac,true,0,110));assert(!memcmp(&a,&b,sizeof a));
 assert(be201::passiveScan(b,{nvm,sizeof nvm},mac,true,124,110));assert(b.scan_params.channel_params.count==1&&b.scan_params.channel_params.channel_config[0].channel_num==124);
 assert(b.scan_params.general_params.flags==0x846&&b.scan_params.general_params.passive_dwell[0]==110&&b.scan_params.general_params.max_out_of_time[0]==120);
 assert(be201::passiveScan(b,{nvm,sizeof nvm},mac,true,124,220));assert(b.scan_params.general_params.passive_dwell[0]==220&&b.scan_params.general_params.max_out_of_time[0]==240&&b.scan_params.general_params.suspend_time[0]==120);
 assert(!be201::passiveScan(b,{nvm,sizeof nvm},mac,true,124,256));assert(!be201::passiveScan(b,{nvm,sizeof nvm},mac,true,14,110));
 nvm[28+4*be201_airport::legacyNvmIndex(124)]=0;assert(!be201::passiveScan(b,{nvm,sizeof nvm},mac,true,124,110));
 puts("PASS passive survey: byte-identical defaults, NVM single-channel/dwell bounds, bounded raw capture and parser histograms");
}
