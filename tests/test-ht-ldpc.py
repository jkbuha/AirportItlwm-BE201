"""Run actual net80211 advertisement/intersection through the native TLC builder."""
from pathlib import Path
import os,subprocess,tempfile
r=Path(__file__).resolve().parents[1]
s=(r/'itl80211/openbsd/net80211/ieee80211_node.c').read_text();a=s.index('void\nieee80211_setup_htcaps(');b=s.index('\n#ifndef IEEE80211_STA_ONLY',a);parse=s[a:b]
s=(r/'itl80211/openbsd/net80211/ieee80211_output.c').read_text();a=s.index('uint8_t *\nieee80211_add_htcaps(uint8_t *frm');b=s.index('\nuint8_t *\nieee80211_add_vhtcaps',a);advertise=s[a:b]
fixture=r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include "itlwm/hal_iwx/be201_native/be201_wire.hpp"
constexpr unsigned IEEE80211_HTCAP_CBW20_40=2,IEEE80211_HTCAP_SGI40=64,IEEE80211_HTCAP_SGI20=32,IEEE80211_HTCAP_GF=16,IEEE80211_HTCAP_LDPC=1,IEEE80211_HTCAP_DSSSCCK40=4096,IEEE80211_HTCAP_TXSTBC=128,IEEE80211_HTCAP_RXSTBC_MASK=768,IEEE80211_MCS_RX_RATE_HIGH=1023,IEEE80211_NODE_HTCAP=1,IEEE80211_ELEMID_HTCAPS=45;
#undef le16toh
#define le16toh(x) (x)
void clrbit(unsigned char*p,unsigned b){p[b/8]&=~(1U<<(b%8));}
void LE_WRITE_2(unsigned char*p,unsigned x){p[0]=x;p[1]=x>>8;}
void LE_WRITE_4(unsigned char*p,unsigned x){LE_WRITE_2(p,x);LE_WRITE_2(p+2,x>>16);}
struct ieee80211_ie_htcap{uint8_t bytes[28];};
struct ieee80211com{uint16_t ic_htcaps=0;uint8_t ic_ampdu_params=23,ic_sup_mcs[10]={255,255};unsigned ic_max_rxrate=144,ic_tx_mcs_set=0,ic_htxcaps=0,ic_txbfcaps=0,ic_aselcaps=0;};
struct ieee80211_node{ieee80211com*ni_ic;unsigned ni_htcaps=0,ni_ampdu_param=0,ni_max_rxrate=0,ni_tx_mcs_set=0,ni_htxcaps=0,ni_txbfcaps=0,ni_aselcaps=0,ni_flags=0;uint8_t ni_rxmcs[10]{};};
'''+parse+advertise+r'''
int main(){
 for(unsigned own=0;own<2;++own)for(unsigned peer=0;peer<2;++peer)for(unsigned wide=0;wide<2;++wide){
  ieee80211com ic;ic.ic_htcaps=12|32|(own?1:0)|(wide?66:0);uint8_t ad[28]{};assert(ieee80211_add_htcaps(ad,&ic)==ad+28);assert(ad[0]==45&&ad[1]==26&&bool(ad[2]&1)==bool(own));
  uint8_t ap[26]{};LE_WRITE_2(ap,12|32|66|(peer?1:0));ap[2]=23;ap[3]=ap[4]=255;
  ieee80211_node n{&ic};ieee80211_setup_htcaps(&n,ap,26);assert(bool(n.ni_htcaps&1)==bool(own&&peer));
  auto ht=be201_airport::ht20Profile(n.ni_rxmcs,2,n.ni_htcaps,n.ni_ampdu_param);
  if(wide)ht=be201_airport::widen40(ht,n.ni_htcaps,5,1);
  assert(ht.valid()&&ht.ldpc==bool(own&&peer)&&ht.width==wide);
  be201::TlcConfigV6 cmd;assert(be201::tlcConfig(cmd,0xff0,3,&ht));assert(cmd.flags==(own&&peer?2:0)&&cmd.width==wide);
  assert(cmd.htRates[0][0]==255&&cmd.htRates[1][0]==255&&cmd.maxMpdu==2304&&!cmd.maxTxOp);
 }
 be201_airport::Ht20Profile legacy{};legacy.ldpc=true;be201::TlcConfigV6 cmd;assert(!legacy.valid()&&!be201::tlcConfig(cmd,0xff0,3,&legacy));
 be201_airport::HtRxCounts counts;
 for(unsigned width=0;width<2;++width)for(unsigned coding=0;coding<2;++coding)for(unsigned gi=0;gi<2;++gi)for(unsigned nss=0;nss<2;++nss)for(unsigned mcs=0;mcs<8;++mcs)
  assert(counts.observe(0x200|(width<<11)|(coding<<16)|(gi<<20)|(nss<<5)|mcs));
 assert(counts.width[0]==64&&counts.width[1]==64&&counts.coding[0]==64&&counts.coding[1]==64&&counts.gi[0]==64&&counts.gi[1]==64);
 assert(!counts.observe(0x100)&&!counts.observe(0x400)&&!counts.observe(0x1200));
 assert(counts.width[0]==64&&counts.width[1]==64);
 puts("Actual net80211 LDPC advertisement/intersection, peer gating, HT20/40 TLC flags, legacy rejection and v3 RX coding/GI/width telemetry passed");
}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.cpp').write_text(fixture)
 subprocess.run(['c++','-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'),check=True)
