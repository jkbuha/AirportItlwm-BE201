#include <initializer_list>
#include <cassert>
#include <cstring>
#include <cstdio>
#include "itlwm/hal_iwx/BE201NativeBss.hpp"
#include "itlwm/hal_iwx/be201_native/be201_wire.hpp"
using namespace be201_airport;
int main(){
 unsigned char desired[6]{},peer[]={2,0,0,0,0,1},otherPeer[]={2,0,0,0,0,2};bool pinned=false;
 WidthTrialPeer trial;assert(trial.arm(pinned,desired,peer)&&pinned&&trial.matches(peer));
 assert(!trial.arm(pinned,desired,peer));assert(trial.release(pinned,desired)&&!pinned&&!trial.active);
 for(auto x:desired)assert(!x);
 pinned=true;memcpy(desired,peer,6);assert(trial.arm(pinned,desired,peer));assert(trial.release(pinned,desired)&&pinned&&WidthTrialPeer::equal(desired,peer));
 memcpy(desired,otherPeer,6);assert(!trial.arm(pinned,desired,peer));
 pinned=false;assert(trial.arm(pinned,desired,peer));memcpy(desired,otherPeer,6);
 assert(!trial.release(pinned,desired)&&pinned&&WidthTrialPeer::equal(desired,otherPeer));
 pinned=false;assert(trial.arm(pinned,desired,peer));pinned=false;assert(!trial.release(pinned,desired)&&!pinned);
 unsigned char invalid[6]{};assert(!trial.arm(pinned,desired,invalid));invalid[0]=1;assert(!trial.arm(pinned,desired,invalid));
 unsigned char nvm[488]{};nvm[7]=1;nvm[8]=3;nvm[12]=3;nvm[16]=3;nvm[24]=110;
 for(unsigned i=0;i<115;++i){nvm[28+i*4]=1;nvm[29+i*4]=3;}
 assert(nvm40Offset(nvm,sizeof(nvm),124)==1);assert(nvm40Offset(nvm,sizeof(nvm),128)==3);
 assert(!nvm40Offset(nvm,sizeof(nvm),1));assert(!nvm40Offset(nvm,sizeof(nvm),181));
 assert(!nvm40Offset(nvm,sizeof(nvm)-1,124));
 unsigned other=legacyNvmIndex(128);nvm[29+other*4]=1;assert(!nvm40Offset(nvm,sizeof(nvm),124));nvm[29+other*4]=3;
 nvm[28+other*4]=0;assert(!nvm40Offset(nvm,sizeof(nvm),124));nvm[28+other*4]=1;
 nvm[8]=1;assert(!nvm40Offset(nvm,sizeof(nvm),124));nvm[8]=3;
 unsigned char mcs[]={255,255};auto base=ht20Profile(mcs,2,12|32,0);
 for(unsigned caps=0;caps<128;++caps)for(unsigned operation=0;operation<8;++operation)for(unsigned permitted: {0U,1U,3U}){
  auto ht=widen40(base,caps,operation,permitted);bool wide=(caps&2)&&(operation&4)&&((operation&3)==permitted)&&(permitted==1||permitted==3);
  assert(ht.valid()&&bool(ht.width)==wide);
  if(wide){assert(ht.control==(permitted==1?0U:4U));assert(ht.sgi20&&ht.sgi==bool(caps&64));}
  else assert(!memcmp(&ht,&base,sizeof(base)));
  be201::TlcConfigV6 tlc;assert(be201::tlcConfig(tlc,0xff0,3,&ht));assert(tlc.width==unsigned(wide));
  assert(tlc.sgi==(wide?(1U|((caps&64)?2U:0U)):1U));
 }
 Bss b{{2,0,0,0,0,1},{2,0,0,0,0,2},124,1,100,1,0xff0,0x150,true,true};b.ht=base;
 ProgrammedPhy state;unsigned calls=0;int failure=0;unsigned expectedAction=1;
 auto send=[&](const be201_mac::iwl_phy_context_cmd &cmd){++calls;assert(cmd.action==expectedAction);assert(cmd.ci.width==b.ht.width&&cmd.ci.ctrl_pos==b.ht.control);assert(cmd.secondary_ctrl_chnl_loc==(b.ht.control^4));return failure;};
 assert(!state.apply(b,true,send)&&calls==1&&state.added&&!state.width);
 assert(!state.apply(b,false,send)&&calls==1);
 b.ht=widen40(base,12|2|32|64,5,1);expectedAction=2;failure=5;
 assert(state.apply(b,false,send)==5&&calls==2&&!state.width);
 failure=0;assert(!state.apply(b,false,send)&&calls==3&&state.width==1);
 assert(!state.apply(b,false,send)&&calls==3);
 b.ht=base;assert(!state.apply(b,false,send)&&calls==4&&!state.width);
 b.channel=1;b.ht=widen40(base,14,5,1);assert(!b.valid());assert(state.apply(b,true,send)==22&&calls==4);
 const unsigned values[]={27,54,81,108,162,216,243,270};
 for(unsigned m=0;m<8;++m)for(unsigned streams=1;streams<=2;++streams)for(unsigned gi=0;gi<2;++gi){
  unsigned index,rate,encoded=0xa00|m|(streams==2?32:0)|(gi<<20);
  assert(htRate(encoded,index,rate)&&index==m+8*(streams-1));unsigned expected=values[m]*streams;if(gi)expected=(expected*10+4)/9;assert(rate==expected);
  assert(!ht20Rate(encoded,index,rate));
 }
 unsigned index,rate;assert(!htRate(0x1207,index,rate));
 puts("PASS HT40 NVM/peer gating, SGI/TLC/PHY wire values, acknowledged-state failure/retry/narrowing, and rates");
}
