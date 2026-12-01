#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include "itlwm/hal_iwx/BE201NativeBss.hpp"
#include "itlwm/hal_iwx/be201_native/be201_wire.hpp"
int main(){
 using namespace be201_airport;unsigned checks=0;unsigned char mcs[]={255,255};
 for(unsigned streams=1;streams<=2;++streams)for(unsigned smps=0;smps<4;++smps)for(unsigned gi=0;gi<2;++gi)for(unsigned a=0;a<32;++a){
  auto p=ht20Profile(mcs,streams,(smps<<2)|(gi?32:0),a);assert(p.valid()&&p.enabled&&p.mcs[0]==255);
  assert(bool(p.mcs[1])==(streams==2&&(smps==1||smps==3)));assert(p.sgi==bool(gi));
  be201::TlcConfigV6 cmd;assert(be201::tlcConfig(cmd,0xff0,streams==2?3:1,&p));
  assert(cmd.mode==1&&cmd.width==0&&cmd.sgi==gi&&cmd.htRates[0][0]==255&&cmd.htRates[1][0]==p.mcs[1]);
  assert(!cmd.htRates[0][1]&&!cmd.htRates[0][2]&&!cmd.htRates[1][1]&&!cmd.htRates[1][2]);++checks;
 }
 auto p=ht20Profile(mcs,2,12,0);be201::TlcConfigV6 cmd;assert(!be201::tlcConfig(cmd,0xff0,1,&p));
 assert(!ht20Profile(nullptr,2,12,0).enabled);mcs[0]=0;assert(!ht20Profile(mcs,2,12,0).enabled);mcs[0]=255;
 Ht20Profile legacy{};assert(be201::tlcConfig(cmd,0xff0,3,&legacy)&&cmd.mode==0&&!cmd.htRates[0][0]);
 const unsigned values[]={13,26,39,52,78,104,117,130};
 for(unsigned nss=1;nss<=2;++nss)for(unsigned gi=0;gi<2;++gi)for(unsigned m=0;m<8;++m)for(unsigned version=2;version<=3;++version){
  unsigned encoded=0x200|m|(gi<<20)|(nss==2?(version==2?16:32):0),index,rate;
  assert(ht20Rate(encoded,index,rate)&&index==m+8*(nss-1));
  unsigned expected=values[m]*nss;if(gi)expected=(expected*10+4)/9;assert(rate==expected);++checks;
 }
 for(unsigned b=0;b<256;++b){unsigned m,rate;bool valid=ht20Rate(0x200|b,m,rate);assert(valid==(!(b&0xc8)&&((b&0x30)!=0x30)));++checks;}
 unsigned index,rate;assert(!ht20Rate(0xa07,index,rate));assert(!ht20Rate(0x300,index,rate));
 Bss b{};unsigned char local[]={2,1,2,3,4,5},peer[]={2,1,2,3,4,6};memcpy(b.local,local,6);memcpy(b.peer,peer,6);
 b.channel=108;b.beaconTU=100;b.dtimPeriod=1;b.legacyRates=0xff0;b.basicRates=0x150;b.aid=1;b.ht=p;b.parameters.qos=true;
 be201_mac::iwl_sta_cfg_cmd station;assert(be201_airport::station(station,b,true,true));assert(station.mimo==1);
 be201_mac::iwl_link_config_cmd link;assert(be201_airport::link(link,b,true,true)&&link.qos_flags==3);
 printf("PASS HT20 profile/TLC/rate checks: %u\n",checks);
}
