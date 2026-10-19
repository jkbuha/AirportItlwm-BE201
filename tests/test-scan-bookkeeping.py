from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1]
s=(r/'itl80211/openbsd/net80211/ieee80211_input.c').read_text()
a=s.index('    /* duplicate detection (see 9.2.9) */');b=s.index('\n#ifndef IEEE80211_STA_ONLY',a)
block=s[a:b]
assert block.count('IEEE80211_RXI_SCAN_ONLY')==2
fixture=r'''
#include <cassert>
#include <cstdint>
#include <sys/types.h>
#include <cstdio>
#define IEEE80211_S_SCAN 1
#define IEEE80211_S_RUN 4
#define IEEE80211_RXI_SAME_SEQ 8
#define IEEE80211_RXI_SCAN_ONLY 16
#define IEEE80211_SEQ_SEQ_SHIFT 4
#define IEEE80211_FC1_RETRY 8
#define IEEE80211_F_BGSCAN 1
#define IEEE80211_F_DESBSSID 2
#define DPRINTF(x) do{}while(0)
#define letoh16(x) (x)
struct Wh{unsigned char i_fc[2]{};uint16_t seq=0;void*i_seq=&seq;};
bool ieee80211_has_seq(Wh*){return true;}
unsigned bgchecks=0,scheduled=0;
struct Node{uint16_t ni_qos_rxseqs[16]{},ni_rxseq=100;int ni_rssi=80,ni_rstamp=42,ni_inact=7;};
struct Ic{int ic_state=4,ic_bgscan_fail=0,ic_flags=0,ic_bgscan_timeout=0;bool ic_bgscan_start=true;struct{unsigned is_rx_dup=0;}ic_stats;
 bool(*ic_node_checkrssi)(Ic*,Node*)=[](Ic*,Node*){++bgchecks;return false;};};
struct Rx{unsigned rxi_flags=0;int rxi_rssi=10,rxi_tstamp=99;};
void timeout_del(int*){}bool timeout_pending(int*){return false;}void timeout_add_msec(int*,int){++scheduled;}
void receive(Ic*ic,Node*ni,Wh*wh,Rx*rxi){
 uint16_t nrxseq=0,*orxseq=nullptr;bool hasqos=false;int tid=0;
'''+block+r'''
out:return;
}
int main(){
 Wh wh;wh.seq=300<<4;Ic ic;Node node;Rx scan;scan.rxi_flags=IEEE80211_RXI_SCAN_ONLY;
 receive(&ic,&node,&wh,&scan);assert(node.ni_rxseq==100&&node.ni_rssi==80&&node.ni_rstamp==42&&node.ni_inact==7&&!bgchecks&&!scheduled);
 Rx current;receive(&ic,&node,&wh,&current);assert(node.ni_rxseq==300&&node.ni_rssi==10&&node.ni_rstamp==99&&node.ni_inact==0&&bgchecks==1&&scheduled==1);
 puts("Actual net80211 bookkeeping: foreign scan frame cannot change link RSSI/sequence/inactivity or trigger scan; current-peer path unchanged");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.cpp';p.write_text(fixture);exe=Path(d)/'test'
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
