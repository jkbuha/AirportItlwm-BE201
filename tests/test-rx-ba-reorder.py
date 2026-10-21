from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'itl80211/openbsd/net80211/ieee80211_input.c').read_text()
def function(name):
 a=s.index('void\n'+name+'(');b=s.index('{',a);depth=1;i=b+1
 while depth:
  if s[i]=='{':depth+=1
  elif s[i]=='}':depth-=1
  i+=1
 return s[a:i]+'\n'
functions=''.join(function(n) for n in ['ieee80211_input_ba','ieee80211_input_ba_seq','ieee80211_input_ba_flush','ieee80211_ba_move_window'])
fixture=r'''
#include "itlwm/hal_iwx/BE201RxBA.hpp"
#include <cassert>
#include <cstdint>
#include <vector>
#include <cstdio>
using u_int16_t=uint16_t;using u_int8_t=uint8_t;
#define SEQ_LT(a,b) ((((uint16_t)(a)-(uint16_t)(b))&4095)>2048)
#define IEEE80211_BA_MAX_WINSZ 64
#define IEEE80211_BA_MAX_WINMISS 8
#define IEEE80211_BA_GAP_TIMEOUT 300
#define IEEE80211_SEQ_SEQ_SHIFT 4
#define IEEE80211_RXI_AMPDU_DONE 1
#define _KASSERT(x) assert(x)
#define letoh16(x) (x)
#define XYLog(...) ((void)0)
struct ieee80211_frame{unsigned char bytes[22];unsigned char i_seq[2];};
struct Packet{ieee80211_frame header{};uint64_t pn;};using mbuf_t=Packet*;
#define mtod(p,T) reinterpret_cast<T>(&(p)->header)
struct ieee80211_rxinfo{unsigned rxi_flags=0;};struct Timer{bool pending=false;};
void timeout_add_usec(Timer*t,unsigned){t->pending=true;}void timeout_add_msec(Timer*t,unsigned){t->pending=true;}
bool timeout_pending(Timer*t){return t->pending;}void timeout_del(Timer*t){t->pending=false;}
struct ieee80211_ba_buf{mbuf_t m=nullptr;ieee80211_rxinfo rxi;};
struct ieee80211_rx_ba{bool ba_firmware_reorder=false;unsigned ba_winstart=4094,ba_winend=61,ba_winsize=64,ba_timeout_val=1,ba_head=0,ba_winmiss=0,ba_missedsn=0,ba_gapwait=0;Timer ba_to,ba_gap_to;ieee80211_ba_buf*ba_buf;};
struct ieee80211_node{ieee80211_rx_ba ni_rx_ba[16];};
struct Stats{unsigned is_ht_rx_frame_below_ba_winstart=0,is_ht_rx_ba_no_buf=0,is_ht_rx_frame_above_ba_winend=0,is_ht_rx_ba_window_jump=0,is_ht_rx_ba_window_slide=0,is_ht_rx_ba_frame_lost=0;};
struct NetStat{unsigned inputErrors=0;};struct _ifnet{NetStat value;NetStat*netStat=&value;};
struct ieee80211com{_ifnet ic_if;Stats ic_stats;};struct mbuf_list{};
unsigned freed=0,replays=0;uint64_t lastPN=0;std::vector<uint64_t> delivered;
void mbuf_freem(Packet*p){++freed;delete p;}
bool ieee80211_has_seq(ieee80211_frame*){return true;}
// The real reorder functions must deliver increasing PNs to the downstream check.
void ieee80211_inputm(_ifnet*,Packet*p,ieee80211_node*,ieee80211_rxinfo*r,mbuf_list*){
 assert(r->rxi_flags&IEEE80211_RXI_AMPDU_DONE);assert(r->rxi_flags&0x40);
 if(p->pn<=lastPN)++replays;else{lastPN=p->pn;delivered.push_back(lastPN);}mbuf_freem(p);
}
void ieee80211_input_ba_flush(ieee80211com*,ieee80211_node*,ieee80211_rx_ba*,mbuf_list*);
void ieee80211_ba_move_window(ieee80211com*,ieee80211_node*,uint8_t,uint16_t,mbuf_list*);
void ieee80211_input_ba_seq(ieee80211com*,ieee80211_node*,uint8_t,uint16_t,mbuf_list*);
'''+functions+r'''

void test_firmware_gap_timer(){
 for(bool firmware:{false,true}){
  ieee80211com ic;ieee80211_node n;ieee80211_ba_buf slots[64];mbuf_list frames;
  auto &ba=n.ni_rx_ba[0];ba.ba_buf=slots;ba.ba_winstart=10;ba.ba_winend=73;ba.ba_firmware_reorder=firmware;
  lastPN=0;delivered.clear();
  auto input=[&](unsigned sn){auto p=new Packet;p->pn=sn;p->header.i_seq[0]=sn<<4;p->header.i_seq[1]=sn>>4;
   ieee80211_rxinfo info{0x40};ieee80211_input_ba(&ic,p,&n,0,&info,&frames);};
  input(11);assert(ba.ba_gapwait==1&&ba.ba_gap_to.pending==!firmware&&lastPN==0);
  input(10);assert((delivered==std::vector<uint64_t>{10,11})&&ba.ba_gapwait==0&&!ba.ba_gap_to.pending);
  // Flush a contiguous frame while another hole remains: the second timer-arm site.
  input(13);input(15);input(12);
  assert(ba.ba_gapwait==1&&ba.ba_gap_to.pending==!firmware);
  input(14);assert((delivered==std::vector<uint64_t>{10,11,12,13,14,15}));
  assert(!ba.ba_gapwait&&!ba.ba_gap_to.pending&&!ic.ic_stats.is_ht_rx_frame_below_ba_winstart);
 }
 lastPN=0;delivered.clear();freed=0;replays=0;
 puts("PASS actual net80211 firmware-only ordering: both software timer-arm paths suppressed, late missing MPDUs preserved, generic software behavior unchanged");
}
int main(){test_firmware_gap_timer();ieee80211com ic;ieee80211_node n;ieee80211_ba_buf buffer[64];n.ni_rx_ba[0].ba_buf=buffer;mbuf_list list;
 auto input=[&](unsigned seq,uint64_t pn){auto p=new Packet;p->pn=pn;p->header.i_seq[0]=seq<<4;p->header.i_seq[1]=seq>>4;ieee80211_rxinfo r{0x40};ieee80211_input_ba(&ic,p,&n,0,&r,&list);};
 input(4094,100);input(0,102);assert(lastPN==100&&n.ni_rx_ba[0].ba_gapwait==1);
 input(4095,101);assert((delivered==std::vector<uint64_t>{100,101,102})&&n.ni_rx_ba[0].ba_winstart==1);
 input(0,102);assert(lastPN==102&&ic.ic_stats.is_ht_rx_frame_below_ba_winstart==1);
 input(2,104);assert(lastPN==102&&BE201RxBA::forward(n.ni_rx_ba[0].ba_winstart,3));
 ieee80211_ba_move_window(&ic,&n,0,3,&list);assert(lastPN==104&&ic.ic_stats.is_ht_rx_ba_frame_lost==1);
 input(3,103);assert(replays==1&&lastPN==104&&n.ni_rx_ba[0].ba_gapwait==0);
 assert(!BE201RxBA::forward(n.ni_rx_ba[0].ba_winstart,1));
 assert(freed==6);
 // Actual BA duplicate handling precedes replay validation. Duplicated
 // buffered or already-delivered MPDUs must never reach the downstream check.
 unsigned priorReplays=replays;
 input(5,106);input(5,106);assert(lastPN==104);
 input(4,105);assert(lastPN==106&&delivered[delivered.size()-2]==105);
 input(5,106);assert(lastPN==106&&replays==priorReplays&&freed==10);

 for(unsigned start: {0U,1U,4090U})for(unsigned window: {1U,4U,16U,64U})for(unsigned jump: {window,2*window+1,500U}){
  for(unsigned fixed: {0U,1U}){
   ieee80211com test;ieee80211_node peer;ieee80211_ba_buf slots[64];auto &ba=peer.ni_rx_ba[0];ba.ba_buf=slots;
   ba.ba_winstart=start;ba.ba_winsize=window;ba.ba_winend=(start+window-1)&4095;
   unsigned sn=(start+jump)&4095,nssn=(sn+1)&4095,target=0;uint64_t priorPN=lastPN;
   if(fixed){assert(BE201RxBA::preAdvance(start,window,sn,nssn,target)&&target==sn);ieee80211_ba_move_window(&test,&peer,0,target,&list);}
   auto packet=new Packet;packet->pn=priorPN+1;packet->header.i_seq[0]=sn<<4;packet->header.i_seq[1]=sn>>4;
   ieee80211_rxinfo meta{0x40};ieee80211_input_ba(&test,packet,&peer,0,&meta,&list);
   ieee80211_ba_move_window(&test,&peer,0,nssn,&list);
   if(fixed)assert(lastPN==priorPN+1&&!test.ic_stats.is_ht_rx_frame_above_ba_winend);
   else if(jump>=2*window)assert(lastPN==priorPN&&test.ic_stats.is_ht_rx_frame_above_ba_winend==1);
   else assert(lastPN==priorPN+1);
  }
 }
 unsigned target=9999;
 for(unsigned start=0;start<4096;++start){
  for(unsigned distance: {0U,1U,63U})assert(!BE201RxBA::preAdvance(start,64,(start+distance)&4095,(start+distance+1)&4095,target));
  assert(!BE201RxBA::preAdvance(start,64,(start-1)&4095,(start+1)&4095,target));
  assert(!BE201RxBA::preAdvance(start,64,(start+100)&4095,(start-1)&4095,target));
  assert(BE201RxBA::preAdvance(start,64,(start+100)&4095,(start+80)&4095,target)&&target==((start+80)&4095));
 }
 puts("PASS actual receive-window regression: old path loses current frame on large jumps; pre-admission NSSN alignment preserves it, sequence wrap and replay guard remain intact");
 puts("PASS actual net80211 reorder: sequence wrap/out-of-order delivery before PN check, duplicate discard, NSSN gap release, metadata preserved, replay still rejected");}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'t.cpp';p.write_text(fixture);exe=Path(d)/'t'
 subprocess.run(['c++','-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
