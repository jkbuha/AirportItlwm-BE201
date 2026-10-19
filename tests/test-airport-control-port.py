from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'AirportItlwm/AirportItlwm.cpp').read_text()
a=s.index('UInt32 AirportItlwm::outputPacket(');b=s.index('UInt32 AirportItlwm::getFeatures()',a);method=s[a:b]
fixture=r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <arpa/inet.h>
using UInt32=unsigned;using IOReturn=unsigned;
constexpr unsigned kIOReturnOutputSuccess=0,kIOReturnOutputDropped=1,MBUF_TYPE_FREE=0,MBUF_PKTHDR=1,IEEE80211_S_RUN=4,ETHERTYPE_PAE=0x888e;
struct Packet{uint8_t data[64]{};unsigned flags=1,type=1,size=64;};using mbuf_t=Packet*;
unsigned freed=0,started=0,controlled=0;bool failControl=false;
unsigned mbuf_flags(Packet*p){assert(p);return p->flags;}unsigned mbuf_type(Packet*p){assert(p);return p->type;}
unsigned mbuf_pkthdr_len(Packet*p){assert(p);return p->size;}
int mbuf_copydata(Packet*p,unsigned start,unsigned n,void*out){if(start+n>p->size)return 1;memcpy(out,p->data+start,n);return 0;}
using ether_header_t=struct Ether{uint8_t addr[12];uint16_t ether_type;} __attribute__((packed));
struct Queue{bool full=true;unsigned tries=0;Packet*queued=nullptr;bool lockEnqueue(Packet*p){++tries;if(full)return false;queued=p;return true;}};
struct NetStat{unsigned outputErrors=0;};
struct _ifnet{struct{Queue*queue;}if_snd;NetStat counters;NetStat*netStat=&counters;void(*if_start)(_ifnet*)=[](_ifnet*){++started;};};
struct IC{int ic_state=4;struct{_ifnet ac_if;}ic_ac;int(*ic_send_eapol)(IC*,Packet*)=nullptr;};
struct Hal{IC value;IC*get80211Controller(){return &value;}};
struct AirportItlwm{Hal*fHalService;void freePacket(Packet*p){assert(p);++freed;delete p;}UInt32 outputPacket(Packet*,void*);};
#define XYLog(...) ((void)0)
'''+method+r'''
Packet*ether(unsigned protocol=0x888e){auto p=new Packet;p->data[12]=protocol>>8;p->data[13]=protocol;return p;}
int main(){
 Hal hal;AirportItlwm driver{&hal};Queue queue;hal.value.ic_ac.ac_if.if_snd.queue=&queue;
 hal.value.ic_send_eapol=[](IC*,Packet*p){++controlled;++freed;delete p;return failControl?1:0;};
 auto baseline=freed;
 assert(driver.outputPacket(ether(),nullptr)==0&&controlled==1&&freed==baseline+1&&!queue.tries&&!started);
 failControl=true;baseline=freed;assert(driver.outputPacket(ether(),nullptr)==1&&controlled==2&&freed==baseline+1&&!queue.tries);
 failControl=false;baseline=freed;assert(driver.outputPacket(ether(0x0800),nullptr)==1&&freed==baseline+1&&queue.tries==1&&started==1);
 queue.full=false;assert(driver.outputPacket(ether(0x0800),nullptr)==0&&queue.tries==2&&started==2);driver.freePacket(queue.queued);
 // Generic drivers retain their old EAPOL output path.
 hal.value.ic_send_eapol=nullptr;assert(driver.outputPacket(ether(),nullptr)==0&&queue.tries==3&&started==3);driver.freePacket(queue.queued);
 assert(driver.outputPacket(nullptr,nullptr)==1);auto invalid=ether();invalid->flags=0;baseline=freed;
 assert(driver.outputPacket(invalid,nullptr)==1&&freed==baseline+1&&queue.tries==3);
 auto stale=ether();stale->type=MBUF_TYPE_FREE;baseline=freed;assert(driver.outputPacket(stale,nullptr)==1&&freed==baseline);delete stale;
 hal.value.ic_state=1;baseline=freed;assert(driver.outputPacket(ether(),nullptr)==1&&freed==baseline+1);
 puts("PASS actual Apple outputPacket: EAPOL bypasses full bulk FIFO via consuming callback; generic/data paths, error ownership, null/invalid/stopped input remain safe");
}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.cpp').write_text(fixture)
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
