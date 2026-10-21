"""Exercise actual native admission plus actual net80211 duplicate validation."""
from pathlib import Path
import os,subprocess,tempfile
r=Path(__file__).resolve().parents[1]
s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
a=s.index('                    const bool old=bool(reorder&')
b=s.index('                    if(duplicate && self->rxBAFirmwareHintSamples',a)
admit=s[a:b]
stack=(r/'itl80211/openbsd/net80211/ieee80211_input.c').read_text()
a=stack.index('    /* duplicate detection (see 9.2.9) */')
b=stack.index('    if (ic->ic_state > IEEE80211_S_SCAN',a)
duplicate=stack[a:b]
fixture=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include "itlwm/hal_iwx/be201_native/be201_wire.hpp"
using u_int16_t=uint16_t;
struct State {unsigned rxBAFirmwareDuplicateHints=0,rxBAFirmwareHintPasses=0,rxBAOldDrops=0,rxBAAMSDUDrops=0;};
bool admit(State&state,bool oldFlag,bool hint,bool amsduFlag){
 uint8_t record[16]{};record[3]=amsduFlag?64:0;if(hint)record[14]=64;
 struct Value{uint8_t*record;}delivery{record};auto value=&delivery;auto self=&state;
 unsigned reorder=oldFlag?0x80000000U:0;bool drop=false;
'''+admit+r'''
 return !drop;
}
struct ieee80211_frame{unsigned char i_fc[2],i_seq[2];};
struct Node{uint16_t ni_qos_rxseqs[16]{},ni_rxseq=0;};
struct Com{unsigned ic_state=2;struct{unsigned is_rx_dup=0;}ic_stats;};
struct Info{unsigned rxi_flags=0;};
constexpr unsigned IEEE80211_S_SCAN=1,IEEE80211_RXI_SCAN_ONLY=1,IEEE80211_RXI_SAME_SEQ=2;
constexpr unsigned IEEE80211_SEQ_SEQ_SHIFT=4,IEEE80211_FC1_RETRY=8;
bool ieee80211_has_seq(ieee80211_frame*){return true;}
#define letoh16(x) (x)
bool stackAccept(Com&com,Node&node,unsigned seq,bool retry,unsigned tid=0){
 ieee80211_frame header{};header.i_fc[1]=retry?8:0;header.i_seq[0]=seq<<4;header.i_seq[1]=seq>>4;
 auto wh=&header;auto ic=&com;auto ni=&node;Info info;auto rxi=&info;
 bool hasqos=true;u_int16_t nrxseq=0,*orxseq=nullptr;
'''+duplicate+r'''
 return true;
out:return false;
}
int main(){
 State state;Com com;Node node;
 // A status hint cannot substitute for host sequence state. A fresh frame
 // follows the normal retry/sequence and, later, CCMP replay validation.
 for(unsigned seq:{100U,101U,102U}){
  assert(admit(state,false,true,false));assert(stackAccept(com,node,seq,false));
  assert(admit(state,false,true,false));assert(!stackAccept(com,node,seq,true));
 }
 assert(state.rxBAFirmwareDuplicateHints==6&&state.rxBAFirmwareHintPasses==6&&com.ic_stats.is_rx_dup==3);
 // Genuine retries are rejected even without the firmware hint; TIDs and
 // sequence wrap remain independently tracked by actual net80211 code.
 assert(admit(state,false,false,false));assert(!stackAccept(com,node,102,true));
 assert(stackAccept(com,node,102,true,1));assert(stackAccept(com,node,4095,false));
 assert(stackAccept(com,node,0,false));assert(!stackAccept(com,node,0,true));
 for(bool hint:{false,true}){
  assert(!admit(state,true,hint,false));assert(!admit(state,false,hint,true));
 }
 assert(state.rxBAOldDrops==2&&state.rxBAAMSDUDrops==2);
 puts("Actual native status-hint admission and net80211 retry/sequence rejection, TID separation, wrap and old/AMSDU exclusions passed");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(fixture)
 subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'),check=True)
