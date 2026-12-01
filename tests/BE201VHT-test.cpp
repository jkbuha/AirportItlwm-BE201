#include <cassert>
#include <initializer_list>
#include <cstdio>
#include <cstring>
#include "itlwm/hal_iwx/BE201NativeBss.hpp"
#include "itlwm/hal_iwx/be201_native/be201_wire.hpp"
using namespace be201_airport;
int main(){
 uint8_t nvm[488]{};nvm[8]=15;nvm[24]=110;
 uint8_t reply[464]{};reply[4]='B';reply[5]='G';reply[8]=16;reply[16]=16;reply[20]=110;
 for(unsigned i=0;i<110;++i){nvm[28+i*4]=1;nvm[29+i*4]=7;reply[24+i*4]=1;reply[25+i*4]=7;}
 be201::ScanRegulatory reg;assert(reg.load({reply,sizeof reply},9));
 const unsigned centers[]={42,58,106,122,138,155,171};
 for(auto center:centers)for(unsigned i=0;i<4;++i){
  unsigned ch=center-6+4*i;assert(center80(ch)==center && nvm80(nvm,sizeof nvm,ch));assert(reg.permits80({nvm,sizeof nvm},ch));
  VhtProfile v;assert(vhtProfile(v,0xfff0,2,16|32|(3U<<23),2,ch,center,0));
  const unsigned positions[]={1,0,4,5};assert(v.control==positions[i] && v.mcs[0]==255 && v.mcs[1]==255);
  Bss b{{2,0,0,0,0,1},{2,0,0,0,0,2},ch,1,100,1,0xff0,0x150,true,true};
  uint8_t mcs[]={255,255};b.ht=ht20Profile(mcs,2,12|32|2|64,23);b.ht=widen40(b.ht,12|32|2|64,i%2?7:5,i%2?3:1);b.vht=v;
  assert(b.valid());be201_mac::iwl_phy_context_cmd cmd;assert(phy(cmd,b,true));assert(cmd.ci.width==2 && cmd.ci.ctrl_pos==positions[i] && cmd.secondary_ctrl_chnl_loc==(positions[i]^4));
  ProgrammedPhy p;unsigned calls=0;
  assert(p.apply(b,false,[&](auto&){++calls;return 5;})==5 && !p.added && !p.width);
  assert(!p.apply(b,false,[&](auto&){++calls;return 0;}) && p.width==2);
  assert(!p.apply(b,false,[&](auto&){++calls;return 0;}) && calls==2);
  be201::TlcConfigV6 tlc;assert(be201::tlcConfig(tlc,0xff0,3,&b.ht,&b.vht));
  assert(sizeof tlc==44 && tlc.mode==2 && tlc.width==2 && tlc.sgi==7 && tlc.flags==2 && tlc.maxMpdu==2304 && !tlc.maxTxOp);
  assert(tlc.htRates[0][0]==255 && tlc.htRates[1][0]==255 && !tlc.htRates[0][1] && !tlc.htRates[1][2]);
  assert(!be201::tlcConfig(tlc,0xff0,1,&b.ht,&b.vht));
  b.vht={};b.ht=ht20Profile(mcs,2,12|32,23);assert(!p.apply(b,false,[&](auto&c){assert(!c.ci.width);return 0;}) && !p.width);
  for(unsigned j=0;j<4;++j){unsigned index=legacyNvmIndex(center-6+j*4);auto old=reg.profiles[index];reg.profiles[index]&=~1024;assert(!reg.permits80({nvm,sizeof nvm},ch));reg.profiles[index]=old;
   auto oldByte=nvm[29+index*4];nvm[29+index*4]&=~4;assert(!reg.permits80({nvm,sizeof nvm},ch));nvm[29+index*4]=oldByte;}
 }
 reg.cap=0;assert(!reg.permits80({nvm,sizeof nvm},108));reg.cap=16;reg.valid=false;assert(!reg.permits80({nvm,sizeof nvm},108));reg.valid=true;reg.count=115;assert(!reg.permits80({nvm,sizeof nvm},108));reg.count=110;
 nvm[8]=7;assert(!reg.permits80({nvm,sizeof nvm},108));nvm[8]=15;
 for(unsigned ch=0;ch<256;++ch)if(!center80(ch))assert(!nvm80(nvm,sizeof nvm,ch));
 assert(vhtMcsMap(0)==65535 && vhtMcsMap(1)==65532 && vhtMcsMap(2)==65520 && vhtMcsMap(3)==65535);
 VhtProfile v;assert(!vhtProfile(v,65535,2,0,2,108,106,0));assert(!vhtProfile(v,65520,3,0,2,108,106,0));assert(!vhtProfile(v,65520,2,0,2,108,122,0));assert(!vhtProfile(v,65520,2,0,3,108,106,0));
 assert(vhtProfile(v,65532,2,0,0,108,106,0)&&v.mcs[0]==255&&!v.mcs[1]);assert(vhtProfile(v,65520,1,0,1,108,106,4)&&!v.mcs[1]);
 assert(!vhtProfile(v,65520,2,0,1,108,106,5));
 VhtRate rate;for(unsigned width=0;width<3;++width)for(unsigned gi=0;gi<2;++gi)for(unsigned nss=1;nss<3;++nss)for(unsigned mcs=0;mcs<8;++mcs){
  for(unsigned format=0;format<2;++format){unsigned f=0x300|(width<<11)|(gi<<20)|(nss==2?(format?32:16):0)|mcs;assert(vhtRate(f,rate)&&rate.width==width&&rate.nss==nss&&rate.mcs==mcs&&rate.sgi==bool(gi)&&rate.halfMbps);}}
 assert(vhtRate(0x300|(2<<11)|(1<<20)|32|7,rate)&&rate.halfMbps==1300);
 assert(vhtRate(0x300|(2<<11)|32|7,rate)&&rate.halfMbps==1170);
 for(unsigned bad:{0x200U,0x400U,0x308U,0x309U,0x330U,0x340U,0x4380U,0x1800U|0x300U,0x200000U|0x300U})assert(!vhtRate(bad,rate));
 puts("PASS native VHT: all80MHz primaries, complete NVM/MCC width gates, maps, malformed profiles,44byte TLC/PHY, acknowledged transitions, HT fallback, v2/v3 rates");
}
