from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
a=s.index('    void clearRxBA(){');b=s.index('    void releaseRxBA(',a);methods=s[a:b]
fixture=r'''
#include "itlwm/hal_iwx/BE201RxBA.hpp"
#include <cassert>
#include <cstdint>
#include <cerrno>
#include <functional>
#include <cstdio>
constexpr int IEEE80211_S_RUN=4,IEEE80211_BA_REQUESTED=1,IEEE80211_BA_AGREED=2;
struct BA{bool ba_firmware_reorder=false;void*ba_buf=(void*)0x1000;unsigned ba_token=7,ba_winstart=4090,ba_winsize=64;int ba_state=IEEE80211_BA_REQUESTED;};
struct ieee80211_node{BA ni_rx_ba[16];int refs=1;};struct Ic{ieee80211_node*ic_bss;int ic_state=4;};
ieee80211_node*ieee80211_ref_node(ieee80211_node*n){assert(n);++n->refs;return n;}
void ieee80211_release_node(Ic*,ieee80211_node*n){assert(n->refs>1);--n->refs;}
unsigned accepts=0,refusals=0;
void ieee80211_addba_req_accept(Ic*,ieee80211_node*n,unsigned tid){assert(n->ni_rx_ba[tid].ba_buf);n->ni_rx_ba[tid].ba_state=2;++accepts;}
void ieee80211_addba_req_refuse(Ic*,ieee80211_node*n,unsigned tid){n->ni_rx_ba[tid].ba_state=0;n->ni_rx_ba[tid].ba_buf=nullptr;++refusals;}
struct Timer{unsigned calls=0;void setTimeoutMS(unsigned n){assert(!n);++calls;}};
struct BE201Log{template<class...T>static void append(const char*,T...){}};
struct BE201CommandMailbox{struct Response{unsigned bytes=4;unsigned char payload[512]{};};};
struct Bridge{int error=0;unsigned id=4,calls=0;std::function<void()>during;
 int exchangeReply(unsigned op,unsigned group,const void*p,unsigned bytes,BE201CommandMailbox::Response&r){
  assert(op==0x16&&group==5&&bytes==16&&BE201RxBA::le32((const unsigned char*)p+4)==2);++calls;
  if(during)during();r.bytes=4;BE201RxBA::put(r.payload,id,4);return error;
 }};
struct State{
 bool firmwareReorder=false;bool rxBAEnabled=true,htEnabled=true,readyFlag=true,associated=true,authorized=true,closing=false;
 unsigned rxBAStart=0,rxBAStop=0,rxBAIds[16]{};ieee80211_node*rxBANodes[16]{};uint64_t rxBAGenerations[16]{};
 unsigned rxBARequests=0,rxBAAccepted=0,rxBAErrors=0;uint64_t transitionGeneration=3;
 Ic value;Timer timer;Timer*transitionTimer=&timer;Bridge commands;unsigned removes=0;
 State(ieee80211_node*n):value{n,4}{}Ic*ic(){return &value;}
 int command(unsigned op,unsigned group,const void*p,unsigned bytes){assert(op==0x16&&group==5&&bytes==16&&BE201RxBA::le32((const unsigned char*)p)==2);++removes;return 0;}
'''+methods+r'''
};
int main(){
 {ieee80211_node n;State s(&n);s.rxBAEnabled=false;assert(s.beginRxBA(&n,0)==EOPNOTSUPP&&n.refs==1);assert(s.beginRxBA(nullptr,0)==EOPNOTSUPP);}
 {ieee80211_node n;State s(&n);assert(s.beginRxBA(&n,0)==EBUSY&&n.refs==2&&s.timer.calls==1);s.processRxBA();assert(s.rxBAIds[0]==5&&n.refs==1&&n.ni_rx_ba[0].ba_state==2);s.endRxBA(0);s.processRxBA();assert(!s.rxBAIds[0]&&s.removes==1);}
 {ieee80211_node n;State s(&n);s.commands.error=EIO;assert(s.beginRxBA(&n,0)==EBUSY);s.processRxBA();assert(!s.rxBAIds[0]&&n.refs==1&&n.ni_rx_ba[0].ba_state==0);}
 {ieee80211_node n;State s(&n);s.commands.id=32;assert(s.beginRxBA(&n,0)==EBUSY);s.processRxBA();assert(!s.rxBAIds[0]&&n.refs==1&&s.rxBAErrors==1);}
 {ieee80211_node n,other;State s(&n);s.commands.during=[&]{++s.transitionGeneration;s.value.ic_bss=&other;};unsigned before=accepts;assert(s.beginRxBA(&n,0)==EBUSY);s.processRxBA();assert(accepts==before&&!s.rxBAIds[0]&&s.removes==1&&n.refs==1);}
 {ieee80211_node n;State s(&n);s.commands.during=[&]{n.ni_rx_ba[0].ba_state=0;n.ni_rx_ba[0].ba_buf=nullptr;s.endRxBA(0);};unsigned before=accepts;assert(s.beginRxBA(&n,0)==EBUSY);s.processRxBA();assert(accepts==before&&!s.rxBAIds[0]&&s.removes==1&&n.refs==1);}
 {ieee80211_node n;State s(&n);s.rxBAIds[1]=5;assert(s.beginRxBA(&n,0)==EBUSY);s.processRxBA();assert(!s.rxBAIds[0]&&s.rxBAIds[1]==5&&n.refs==1&&s.removes==1);}
 {ieee80211_node n;State s(&n);assert(s.beginRxBA(&n,0)==EBUSY);assert(s.beginRxBA(&n,1)==EBUSY);assert(n.refs==3);s.clearRxBA();assert(n.refs==1&&!s.rxBAStart&&!s.rxBAStop);s.processRxBA();assert(s.commands.calls==0);}
 {ieee80211_node n;State s(&n);assert(s.beginRxBA(&n,0)==EBUSY);assert(s.beginRxBA(&n,1)==EBUSY);s.commands.during=[&]{++s.transitionGeneration;};s.processRxBA();assert(n.refs==2&&s.rxBAStart==2);s.processRxBA();assert(n.refs==1&&!s.rxBAStart);}
 puts("PASS actual RXBA deferred lifecycle: success/remove, errors, stale association, DELBA during allocation, duplicate BAID, cancellation/refcounts and pending-task requeue");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'t.cpp';p.write_text(fixture);exe=Path(d)/'t'
 subprocess.run(['c++','-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
