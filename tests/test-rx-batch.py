#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1]
s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
a=s.index('    void enqueueReceiveBatch(');b=s.index('    void flushReceive()',a)
methods=s[a:b]
fixture=r'''#include <cassert>
#include <vector>
#include <cstdio>
struct Packet{unsigned id;Packet*next=nullptr;};using mbuf_t=Packet*;
Packet*mbuf_nextpkt(Packet*p){return p->next;}void mbuf_setnextpkt(Packet*p,Packet*n){p->next=n;}
void mbuf_freem(Packet*p){delete p;}
struct mbuf_list{Packet*ml_head=nullptr,*ml_tail=nullptr;unsigned ml_len=0;};
bool ml_empty(mbuf_list*l){return !l->ml_head;}unsigned ml_len(mbuf_list*l){return l->ml_len;}
'''
# Use real production list operations, rather than a separate queue implementation.
h=(r/'itl80211/openbsd/sys/_mbuf.h').read_text()
a=h.index('static inline void\nml_init(');b=h.index('static inline mbuf_t\nml_dechain(',a)
ops=h[a:b]
fixture+=ops+r'''
std::vector<unsigned> delivered;unsigned flushes=0;
struct Ifnet{};struct Ic{struct{Ifnet ac_if;}ic_ac;};
void if_input(Ifnet*,mbuf_list*l){++flushes;while(auto p=ml_dequeue(l)){delivered.push_back(p->id);delete p;}}
struct State{mbuf_list rxBatch;unsigned rxBatchLimit=32,rxBatchFlushes=0,rxBatchPeak=0;bool receiving=false;Ic value;
Ic*ic(){return &value;}
void add(unsigned id){mbuf_list frames;ml_init(&frames);ml_enqueue(&frames,new Packet{id});enqueueReceiveBatch(&frames);assert(ml_empty(&frames));}
'''
main=r'''};
int main(){
 {State s;for(unsigned n=0;n<65;++n)s.add(n);assert(flushes==2&&ml_len(&s.rxBatch)==1&&s.rxBatchPeak==32);
 s.deliverReceiveBatch();assert(flushes==3&&s.rxBatchFlushes==3&&ml_empty(&s.rxBatch));
 for(unsigned n=0;n<65;++n)assert(delivered[n]==n);
 s.deliverReceiveBatch();assert(flushes==3);assert(!s.receiving);
 s.receiving=true;s.add(65);s.deliverReceiveBatch();assert(s.receiving);}
 {State s;s.rxBatchLimit=1;unsigned before=flushes;for(unsigned n=0;n<65;++n)s.add(n);
 assert(flushes-before==65&&ml_empty(&s.rxBatch)&&s.rxBatchPeak==1);}
 puts("PASS actual RX batching/list methods: ordered delivery, 32-frame bound, end-pass tail, empty flush, reentrancy guard, live single-frame mode");}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.cpp';p.write_text(fixture+methods+main);exe=Path(d)/'test'
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
