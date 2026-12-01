"""Exercise actual shared VHT IE construction/intersection/negotiation into native ABI."""
from pathlib import Path
import re,subprocess,tempfile,os
r=Path(__file__).resolve().parents[1]
def extract(path,start,end):
 s=(r/path).read_text();a=s.index(start);return s[a:s.index(end,a)]
parse=extract('itl80211/openbsd/net80211/ieee80211_node.c','void\nieee80211_setup_vhtcaps(', '\n#ifndef IEEE80211_STA_ONLY')
advertise=extract('itl80211/openbsd/net80211/ieee80211_output.c','uint8_t *\nieee80211_add_vhtcaps(', '\nuint8_t *\nieee80211_add_hecaps')
nego=extract('itl80211/openbsd/net80211/ieee80211_proto.c','void\nieee80211_vht_negotiate(', '\nint\nieee80211_he_supported')
# Pull the real macro definitions and dependencies from the shared headers.
macros={}
for name in ('ieee80211.h','ieee80211_var.h','ieee80211_node.h','ieee80211_ioctl.h'):
 s=(r/'itl80211/openbsd/net80211'/name).read_text()
 lines=iter(s.splitlines());
 for line in lines:
  if not re.match(r'^#define\s+',line):continue
  block=line
  while block.endswith('\\'):block+='\n'+next(lines)
  m=re.match(r'#define\s+(\w+)',block)
  if m:macros[m.group(1)]=block
fixture=r"""
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#if defined(__APPLE__)
#include <libkern/OSByteOrder.h>
#define htole16(x) OSSwapHostToLittleInt16(x)
#define le16toh(x) OSSwapLittleToHostInt16(x)
#else
#include <endian.h>
#endif
#include "itlwm/hal_iwx/BE201NativeBss.hpp"
#include "itlwm/hal_iwx/be201_native/be201_wire.hpp"
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define XYLog(...) ((void)0)
#define le16dec(p) be201::le16(p)
#define le32dec(p) be201::le32(p)
#define cpu_to_le16(x) (x)
#define u32_get_bits(x,m) (((x)&(m))>>__builtin_ctz(m))
void LE_WRITE_2(uint8_t*p,unsigned x){p[0]=x;p[1]=x>>8;}
void LE_WRITE_4(uint8_t*p,unsigned x){LE_WRITE_2(p,x);LE_WRITE_2(p+2,x>>16);}
struct ieee80211_ie_vhtcap{uint8_t bytes[14];};
struct ieee80211_channel{unsigned ic_flags=0,ic_freq=0,ic_center_freq1=0,ic_center_freq2=0;};
struct ieee80211com{
 unsigned ic_htcaps=0,ic_vhtcaps=0,ic_caps=0,ic_modecaps=0,ic_flags=0,ic_userflags=0;
 uint16_t ic_vht_rx_mcs_map=65535,ic_vht_tx_mcs_map=65535,ic_vht_rx_highest=0,ic_vht_tx_highest=0;
 struct{unsigned is_vht_nego_no_mandatory_mcs=0,is_vht_nego_bad_crypto=0;}ic_stats;
};
struct ieee80211_node{
 ieee80211_channel*ni_chan=nullptr;unsigned ni_flags=0,ni_vhtcaps=0,ni_rsnciphers=0,ni_vht_chan1=0,ni_vht_chan2=0,ni_vht_chanwidth=0,ni_chw=0,ni_htop1=0;
 struct{uint16_t rx_mcs_map=65535,tx_mcs_map=65535,rx_highest=0,tx_highest=0;}ni_vht_mcsinfo;
};
unsigned ieee80211_ieee2mhz(unsigned ch,unsigned){return ch?5000+ch*5:0;}
"""
support=r"""
int ieee80211_node_supports_vht(ieee80211_node*n){return n->ni_flags&IEEE80211_NODE_VHTCAP;}
int ieee80211_node_supports_vht_sgi80(ieee80211_node*n){return ieee80211_node_supports_vht(n)&&(n->ni_vhtcaps&IEEE80211_VHTCAP_SHORT_GI_80);}
int ieee80211_node_supports_vht_sgi160(ieee80211_node*n){return ieee80211_node_supports_vht(n)&&(n->ni_vhtcaps&IEEE80211_VHTCAP_SHORT_GI_160);}
"""
main=r"""
int main(){using namespace be201_airport;
 for(unsigned streams=1;streams<=2;++streams)for(unsigned peerStreams=1;peerStreams<=2;++peerStreams)for(unsigned gi=0;gi<2;++gi)for(unsigned ldpc=0;ldpc<2;++ldpc){
  ieee80211com ic;ic.ic_vhtcaps=16|32|(3U<<23);ic.ic_vht_rx_mcs_map=ic.ic_vht_tx_mcs_map=vhtMcsMap(streams);ic.ic_flags=IEEE80211_F_VHTON;ic.ic_modecaps=1U<<IEEE80211_MODE_11AC;
  uint8_t ad[14]{};assert(ieee80211_add_vhtcaps(ad,&ic)==ad+14);assert(ad[0]==IEEE80211_ELEMID_VHT_CAP&&ad[1]==12);
  assert(be201::le16(ad+6)==vhtMcsMap(streams)&&be201::le16(ad+10)==vhtMcsMap(streams));
  assert((be201::le32(ad+2)&IEEE80211_VHTCAP_SUPP_CHAN_WIDTH_MASK)==0);
  uint8_t ap[14]{};LE_WRITE_4(ap+2,(gi?32:0)|(ldpc?16:0)|(7U<<23));LE_WRITE_2(ap+6,peerStreams==2?0xfffa:0xfffe);LE_WRITE_2(ap+10,peerStreams==2?0xfffa:0xfffe);
  ieee80211_channel ch;ch.ic_flags=IEEE80211_CHAN_5GHZ;ch.ic_freq=5540;
  ieee80211_node n;n.ni_chan=&ch;n.ni_chw=IEEE80211_CHAN_WIDTH_40;n.ni_vht_chanwidth=1;n.ni_vht_chan1=106;
  ieee80211_setup_vhtcaps(&ic,&n,ap);assert(n.ni_vht_mcsinfo.rx_mcs_map==vhtMcsMap(streams<peerStreams?streams:peerStreams));
  ieee80211_vht_negotiate(&ic,&n);assert((n.ni_flags&IEEE80211_NODE_VHT)&&n.ni_chw==IEEE80211_CHAN_WIDTH_80&&ch.ic_center_freq1==5530);
  VhtProfile v;assert(vhtProfile(v,n.ni_vht_mcsinfo.rx_mcs_map,streams,n.ni_vhtcaps,2,108,n.ni_vht_chan1,0));assert(v.sgi80==bool(gi)&&v.ldpc==bool(ldpc));assert(bool(v.mcs[1])==bool(streams==2&&peerStreams==2));
  uint8_t mcs[]={255,255};auto ht=ht20Profile(mcs,streams,12|32|2|64,23);ht=widen40(ht,12|32|2|64,5,1);be201::TlcConfigV6 cmd;
  assert(be201::tlcConfig(cmd,0xff0,streams==2?3:1,&ht,&v)&&cmd.width==2&&cmd.mode==2&&cmd.htRates[0][0]==255&&bool(cmd.htRates[1][0])==bool(streams==2&&peerStreams==2));
  ic.ic_flags=0;ieee80211_vht_negotiate(&ic,&n);assert(!(n.ni_flags&IEEE80211_NODE_VHT));
  ic.ic_flags=IEEE80211_F_VHTON|IEEE80211_F_WEPON;ieee80211_vht_negotiate(&ic,&n);assert(!(n.ni_flags&IEEE80211_NODE_VHT));
  ic.ic_flags=IEEE80211_F_VHTON|IEEE80211_F_RSNON;n.ni_rsnciphers=IEEE80211_CIPHER_TKIP;ieee80211_vht_negotiate(&ic,&n);assert(!(n.ni_flags&IEEE80211_NODE_VHT));
  ic.ic_flags=IEEE80211_F_VHTON;n.ni_rsnciphers=0;ch.ic_flags=IEEE80211_CHAN_2GHZ;ieee80211_vht_negotiate(&ic,&n);assert(!(n.ni_flags&IEEE80211_NODE_VHT));
 }
 puts("PASS actual net80211 VHT advertisement, MCS/capability intersection,80MHz negotiation, PHY/TLC profile, single-stream peer, and disabled/WEP/TKIP/2GHz fallback");
}
"""
needed=set(re.findall(r'IEEE80211_\w+',parse+advertise+nego+fixture+support+main))
needed|={x+'_S'for x in needed if x+'_S'in macros}
while True:
 deps=set(re.findall(r'IEEE80211_\w+','\n'.join(macros[x]for x in needed if x in macros)))
 if deps<=needed:break
 needed|=deps
missing=needed-set(macros)
enums=[]
for path in (r/'itl80211/openbsd/net80211').glob('*.h'):
 for block in re.findall(r'enum\s*\w*\s*\{[^{}]*\}\s*;',path.read_text()):
  found=set(re.findall(r'IEEE80211_\w+',block))&missing
  if found:enums.append(block);missing-=found
assert not missing,missing
source=fixture+'\n'+'\n'.join(enums)+'\n' +'\n'.join(macros[k]for k in sorted(needed) if k in macros)+'\n'+support+parse+advertise+nego+main
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'vht.cpp').write_text(source)
 subprocess.run(['c++','-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p/'vht.cpp'),'-o',str(p/'vht')],check=True)
 subprocess.run([str(p/'vht')],env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'),check=True)
