from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
a=s.index('    int queueEapol(');b=s.index('\n};\n\nbool ItlBE201::match',a);method=s[a:b]
fixture=r'''
#include "itlwm/hal_iwx/BE201NativeTx.hpp"
#include <cassert>
#include <cerrno>
#include <cstdio>
#include <memory>
#include <vector>
#include <arpa/inet.h>
constexpr unsigned IFF_RUNNING=1,ETHERTYPE_PAE=0x888e,IEEE80211_CIPHER_CCMP=8;
struct ether_header{unsigned char a[12];uint16_t ether_type;} __attribute__((packed));
struct Packet{std::vector<uint8_t> bytes;};using mbuf_t=Packet*;
unsigned freed=0;void mbuf_freem(Packet*p){++freed;delete p;}
unsigned mbuf_len(Packet*p){return p->bytes.size();}unsigned mbuf_pkthdr_len(Packet*p){return p->bytes.size();}
int mbuf_pullup(Packet**,unsigned){assert(false);return 1;}
int mbuf_copydata(Packet*p,unsigned offset,unsigned bytes,void*out){
 if(offset+bytes>p->bytes.size())return 1;memcpy(out,p->bytes.data()+offset,bytes);return 0;
}
struct ieee80211_frame{unsigned char bytes[24];};
struct ieee80211_key{unsigned k_cipher=8,k_len=16;uint64_t k_tsc=7,k_rsc=0;};
struct ieee80211_node{unsigned refs=1;};ieee80211_key key;ieee80211_node node;
bool encrypted=false,encapFail=false;
struct NetStat{unsigned outputPackets=0,outputErrors=0;};struct Ifnet{unsigned if_flags=1;NetStat stat;NetStat*netStat=&stat;};
struct IC{struct{Ifnet ac_if;}ic_ac;};
Packet*ieee80211_encap(Ifnet*,Packet*p,ieee80211_node**out){
 mbuf_freem(p);if(encapFail)return nullptr;
 auto frame=new Packet;frame->bytes.resize(131);auto f=frame->bytes.data();f[0]=8;f[1]=encrypted?0x41:1;f[22]=0x30;
 uint8_t snap[]={0xaa,0xaa,3,0,0,0,0x88,0x8e};memcpy(f+24,snap,8);f[33]=3;f[37]=3;f[38]=2;
 *out=&node;++node.refs;return frame;
}
ieee80211_key*ieee80211_get_txkey(IC*,ieee80211_frame*,ieee80211_node*){return &key;}
void ieee80211_release_node(IC*,ieee80211_node*n){assert(n->refs>1);--n->refs;}
using IOInterruptState=int;int IOSimpleLockLockDisableInterrupt(int){return 0;}void IOSimpleLockUnlockEnableInterrupt(int,int){}
struct BE201Log{template<class...A>static void append(const char*,A...) {}};
struct State{
 bool closing=false,readyFlag=true,authorized=true;IC local;IC*ic(){return &local;}int txLock=0;
 struct{uint8_t data[2304];}frameWorkspace;uint8_t validationWorkspace[4096];
 struct{void observe(unsigned,uint64_t,uint64_t){}}keyState;
 be201_airport::TxQueue data,management;
 unsigned eapolTx=0,eapolPeerQueued=0,eapolPeerFailed=0,txFrames=0,txProtected=0;
 void publish(){}void publishLog(){}
'''+method+r'''
};
Packet*ether(unsigned protocol=0x888e){
 auto p=new Packet;p->bytes.resize(14);p->bytes[12]=protocol>>8;p->bytes[13]=protocol;return p;
}
int main(){
 auto s=std::make_unique<State>();s->data.start();s->management.start();uint8_t bulk[64]{};bulk[0]=8;bulk[1]=1;
 for(unsigned i=0;i<64;++i)assert(s->data.submit(bulk,64,false,true)==be201_airport::TxQueue::Accepted);
 assert(s->data.queued()==64);
 for(bool protect:{false,true}){
  encrypted=protect;auto old=key.k_tsc;assert(s->queueEapol(ether())==0);
  be201_airport::TxQueue::Frame f;assert(s->management.take(f)&&f.highPriority&&f.hardwareKey==protect);
  assert(f.data[0]==8&&f.data[22]==0x30&&f.bytes==131&&s->data.queued()==64&&node.refs==1);
  assert(key.k_tsc==old+unsigned(protect));
  uint8_t command[4096];be201_airport::TxLayout layout;
  assert(be201_airport::txCommand(command,sizeof command,f.data,f.bytes,7,0,f.hardwareKey,true,layout,f.highPriority));
  assert((be201_airport::get16(command+6)&4)&&bool(be201_airport::get16(command+6)&2)==!protect);
 }
 assert(s->eapolPeerQueued==2&&s->txProtected==1);
 for(unsigned i=0;i<64;++i)assert(s->management.submit(bulk,64,false,true)==be201_airport::TxQueue::Accepted);
 assert(s->queueEapol(ether())==ENOBUFS&&node.refs==1);
 assert(s->queueEapol(ether(0x0800))==EINVAL&&node.refs==1);
 s->closing=true;assert(s->queueEapol(ether())==ENXIO);s->closing=false;
 s->management.stop();s->management.start();key.k_tsc=(1ULL<<48)-1;
 assert(s->queueEapol(ether())==ENOBUFS&&key.k_tsc==(1ULL<<48)-1&&node.refs==1);
 encapFail=true;assert(s->queueEapol(ether())==EINVAL&&node.refs==1);
 assert(s->eapolPeerQueued==2&&s->eapolPeerFailed==2);
 puts("PASS actual EAPOL path: full bulk queue cannot block plaintext/protected rekey replies; peer FIFO/high-priority flag, sequence, PN monotonicity, capacity errors, invalid/stopped input and ownership");
}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.cpp').write_text(fixture)
 subprocess.run(['c++','-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
