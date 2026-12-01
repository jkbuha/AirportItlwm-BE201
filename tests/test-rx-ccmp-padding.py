#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1]
# Fixed regression fixtures from development commit b85d2a2; no private git history needed.
def old(path):return (r/'tests/fixtures/stage74'/Path(path).name).read_text()
view=old('itlwm/hal_iwx/BE201RxView.hpp').replace('#pragma once','').replace('BE201RxView','OldRxView')
bridge=old('itlwm/hal_iwx/BE201NativeRxAdapter.hpp').replace('#pragma once','').replace('#include "BE201RxView.hpp"','').replace('#include "be201_native/be201_rings.hpp"','').replace('BE201RxView','OldRxView').replace('be201ReceiveIntoNet80211','oldReceive')
current=(r/'itlwm/hal_iwx/BE201NativeRxAdapter.hpp').read_text().replace('#pragma once','').replace('#include "BE201RxView.hpp"','#include "itlwm/hal_iwx/BE201RxView.hpp"').replace('#include "be201_native/be201_rings.hpp"','')
pre=r'''
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include <cstdint>
struct Packet{std::vector<unsigned char> bytes;};using mbuf_t=Packet*;
struct IOEthernetController{mbuf_t allocatePacket(unsigned n){return new Packet{std::vector<unsigned char>(n)};}};
struct ieee80211com{};struct ieee80211_frame{};struct ieee80211_node{};struct mbuf_list{};
struct ieee80211_rxinfo{unsigned rxi_flags=0;};constexpr unsigned IEEE80211_RXI_HWDEC=1,MBUF_DONTWAIT=0;
void mbuf_freem(Packet*p){delete p;}
int mbuf_copyback(Packet*p,unsigned offset,unsigned bytes,const void*data,unsigned){if(offset+bytes>p->bytes.size())return 1;memcpy(p->bytes.data()+offset,data,bytes);return 0;}
#define mtod(p,T) reinterpret_cast<T>((p)->bytes.data())
ieee80211_node node;std::vector<unsigned char> delivered;unsigned flags;
ieee80211_node*ieee80211_find_rxnode(ieee80211com*,ieee80211_frame*){return &node;}
void ieee80211_release_node(ieee80211com*,ieee80211_node*){}
void ieee80211_inputm(void*,Packet*p,ieee80211_node*,ieee80211_rxinfo*info,mbuf_list*){delivered=p->bytes;flags=info->rxi_flags;delete p;}
// Only the adapter's ifnet-address member is needed in this fixture.
struct ICWithIf:ieee80211com{struct{int ac_if;}ic_ac;};
'''
# Bridge signature uses the real ic member shape; supply that minimal field.
pre=pre.replace('struct ieee80211com{};','struct ieee80211com{struct{int ac_if;}ic_ac;};')
main=r'''
int main(){IOEthernetController controller;ieee80211com ic;mbuf_list frames;unsigned checks=0,reproduced=0;
for(unsigned qos=0;qos<2;++qos)for(unsigned addr4=0;addr4<2;++addr4)for(unsigned htc=0;htc<=qos;++htc)
for(unsigned crypt=0;crypt<2;++crypt)for(unsigned pad=0;pad<=2;pad+=2)for(unsigned tail: {0U,4U,8U})for(unsigned payload: {1U,8U,42U,100U}){
 unsigned hdr=24+addr4*6+qos*2+htc*4,iv=crypt?8:0;
 std::vector<unsigned char> expected(hdr+iv+payload),record(64+expected.size()+pad+tail,0);
 for(unsigned i=0;i<expected.size();++i)expected[i]=static_cast<unsigned char>(17+i*13);
 expected[0]=qos?0x88:0x08;expected[1]=(addr4?3:2)|(crypt?0x40:0)|(htc?0x80:0);
 if(iv){const unsigned char ccmp[]={1,2,0,0x20,3,4,5,6};memcpy(expected.data()+hdr,ccmp,8);}
 unsigned n=unsigned(record.size())-64;record[0]=n&255;record[1]=n>>8;record[2]=tail/2<<4;record[3]=pad?0x20:0;
 unsigned status=crypt?0x243:3;record[12]=status&255;record[13]=status>>8;
 memcpy(record.data()+64,expected.data(),hdr+iv);
 for(unsigned i=0;i<pad;++i)record[64+hdr+iv+i]=0xfa+i;
 memcpy(record.data()+64+hdr+iv+pad,expected.data()+hdr+iv,payload);
 assert(oldReceive(&controller,&ic,record.data(),unsigned(record.size()),{},&frames));
 if(crypt&&pad){assert(delivered!=expected);++reproduced;}else assert(delivered==expected);
 assert(be201ReceiveIntoNet80211(&controller,&ic,record.data(),unsigned(record.size()),{},&frames));
 assert(delivered==expected);assert(bool(flags&IEEE80211_RXI_HWDEC)==bool(crypt));++checks;
}
printf("PASS actual native receive bridge: %u layouts byte-for-byte; reproduced %u old CCMP-IV corruptions; plain/unpadded paths preserved\n",checks,reproduced);
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'rx.cpp';p.write_text(pre+view+bridge+current+main);exe=Path(d)/'rx'
 subprocess.run(['c++','-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
