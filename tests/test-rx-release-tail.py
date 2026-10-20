"""Exercise real firmware RX dispatch and batching for release-only completion passes."""
from pathlib import Path
import os,subprocess,tempfile
r=Path(__file__).resolve().parents[1]
engine=(r/'itlwm/hal_iwx/BE201NativeEngine.hpp').read_text()
a=engine.index('                            if(booted && (packet[4]==0xc2');b=engine.index('                            if (booted && packet[4]==0x0f',a)
dispatch=engine[a:b]
flush=engine[engine.index('                        if(receivePending)callbacks.flushReceive();'):].splitlines()[0]
s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text();a=s.index('    void enqueueReceiveBatch(');b=s.index('    void flushReceive()',a);methods=s[a:b]
h=(r/'itl80211/openbsd/sys/_mbuf.h').read_text();a=h.index('static inline void\nml_init(');b=h.index('static inline mbuf_t\nml_dechain(',a);ops=h[a:b]
fixture=r'''
#include <cassert>
#include <vector>
#include <cstdio>
struct Packet{unsigned id;Packet*next=nullptr;};using mbuf_t=Packet*;
Packet*mbuf_nextpkt(Packet*p){return p->next;}void mbuf_setnextpkt(Packet*p,Packet*n){p->next=n;}
void mbuf_freem(Packet*p){delete p;}
struct mbuf_list{Packet*ml_head=nullptr,*ml_tail=nullptr;unsigned ml_len=0;};
bool ml_empty(mbuf_list*l){return !l->ml_head;}unsigned ml_len(mbuf_list*l){return l->ml_len;}
'''+ops+r'''
std::vector<unsigned> delivered;
struct Ifnet{};struct Ic{struct{Ifnet ac_if;}ic_ac;};
void if_input(Ifnet*,mbuf_list*l){while(auto p=ml_dequeue(l)){delivered.push_back(p->id);delete p;}}
struct State{
 mbuf_list rxBatch{};unsigned rxBatchLimit=32,rxBatchFlushes=0,rxBatchPeak=0,next=0,releases=0,mpdus=0,flushCalls=0;
 bool receiving=false;Ic context;Ic*ic(){return &context;}
 void append(unsigned count){mbuf_list frames{};ml_init(&frames);while(count--)ml_enqueue(&frames,new Packet{next++});enqueueReceiveBatch(&frames);}
 // Firmware release may emit nothing (stale NSSN), or a short queued batch.
 void receiveRelease(unsigned,const unsigned char*p,unsigned bytes){assert(bytes==4);++releases;append(*p);}
 void receive(const unsigned char*p,unsigned bytes){assert(bytes==4);++mpdus;append(*p);}
 void flushReceive(){++flushCalls;deliverReceiveBatch();}
'''+methods+r'''
};
void pass(bool booted,const std::vector<std::vector<unsigned char>>&packets,State &callbacks){
 bool receivePending=false;
 for(auto &data:packets){const unsigned char*packet=data.data();unsigned length=8;
'''+dispatch+r'''
 }
'''+flush+r'''
}
std::vector<unsigned char> packet(unsigned opcode,unsigned group,unsigned count){std::vector<unsigned char> p(12);p[4]=opcode;p[5]=group;p[8]=count;return p;}
int main(){
 for(unsigned op:{0xc2U,0xc3U})for(unsigned group:{0U,1U})for(unsigned count:{0U,1U,7U,31U,32U,33U,64U}){
  State s;delivered.clear();pass(true,{packet(op,group,count)},s);
  assert(s.releases==1&&s.mpdus==0&&s.flushCalls==1);
  assert(ml_empty(&s.rxBatch)&&delivered.size()==count);
  for(unsigned i=0;i<count;++i)assert(delivered[i]==i);
 }
 for(bool booted:{false,true})for(unsigned op:{0xc2U,0xc3U,0xc1U,0xffU})for(unsigned group:{0U,1U,2U}){
  State s;delivered.clear();pass(booted,{packet(op,group,1)},s);
  bool release=booted&&(op==0xc2||op==0xc3)&&group<=1;
  bool data=booted&&op==0xc1&&group==0;
  assert(s.releases==unsigned(release)&&s.mpdus==unsigned(data));assert(s.flushCalls==unsigned(release||data));assert(delivered.size()==unsigned(release||data));
 }
 State s;delivered.clear();pass(true,{packet(0xc2,0,5),packet(0xc1,0,8),packet(0xc3,1,24)},s);
 assert(s.flushCalls==1&&s.rxBatchFlushes==1&&ml_empty(&s.rxBatch)&&delivered.size()==37);
 for(unsigned i=0;i<37;++i)assert(delivered[i]==i);
 unsigned before=s.flushCalls;pass(true,{},s);assert(s.flushCalls==before);
 puts("PASS actual engine dispatch plus RX list/batch: release-only tails, empty releases, 32-frame boundary, mixed ordered pass, boot/group exclusions");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(fixture)
 subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'),check=True)
