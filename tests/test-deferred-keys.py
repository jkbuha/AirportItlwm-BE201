"""Actual HAL key admission/completion methods, with firmware sleeps mocked."""
from pathlib import Path
import subprocess, tempfile
r=Path(__file__).resolve().parents[1]
s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
a=s.index('    void clearPendingKeys(){')
helpers=s[a:s.index('    void completeWCLMacRestart(',a)]
a=s.index('int ItlBE201::setKey(')
setter=s[a:s.index('void ItlBE201::deleteKey(',a)]
a=s.index('void ItlBE201::deleteKey(')
deleter=s[a:s.index('int ItlBE201::sendEapol(',a)]
code=r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cerrno>
#include <functional>
#include <cstdio>
constexpr unsigned IEEE80211_NUM_TID=16;
constexpr int IEEE80211_CIPHER_CCMP=4,IEEE80211_KEY_GROUP=1,IEEE80211_KEY_IGTK=4,IEEE80211_KEY_SWCRYPTO=128;
constexpr int IEEE80211_S_RUN=4,IEEE80211_S_ASSOC=3,IEEE80211_S_SCAN=1,RNSA_SUPP_PTKDONE=3,IEEE80211_NODE_TXRXPROT=8,LINK_STATE_DOWN=0,LINK_STATE_UP=1;
struct ieee80211_key{unsigned k_id=0;int k_cipher=4;unsigned k_flags=0,k_len=16;uint64_t k_rsc[16]{},k_mgmt_rsc=0,k_tsc=0;uint8_t k_key[32]{};void*k_priv=nullptr;};
struct Node{uint8_t ni_bssid[6]{2,3,4,5,6,7};int ni_rsn_supp_state=3;unsigned ni_flags=8;unsigned ni_associd=1;int ni_port_valid=0;ieee80211_key ni_pairwise_key;};
struct ieee80211com{void*ic_softc=nullptr;Node*ic_bss=nullptr;int ic_state=4,link=0,ups=0;ieee80211_key ic_nw_keys[4];};
using ieee80211_node=Node;
void ieee80211_set_link_state(ieee80211com*ic,int state){ic->link=state;if(state)++ic->ups;}
namespace be201_airport{void wipe(void*p,size_t n){volatile uint8_t*b=(volatile uint8_t*)p;while(n--)*b++=0;}}
struct BE201Log{template<class...T>static void append(const char*,T...){}};
struct Timer{unsigned calls=0;void setTimeoutMS(unsigned n){assert(!n);++calls;}};
struct Guard{bool have[5]{};uint8_t bytes[5][16]{};uint64_t tx[5]{};
 bool same(unsigned i,const uint8_t*k){return have[i]&&!memcmp(bytes[i],k,16);}
 void remember(unsigned i,const uint8_t*k,uint64_t t,const uint64_t*){have[i]=true;memcpy(bytes[i],k,16);tx[i]=t;}
 void restore(unsigned i,uint64_t&t,uint64_t*){if(t<tx[i])t=tx[i];else tx[i]=t;}
};
struct State;
struct ItlBE201{State*state;static int setKey(ieee80211com*,Node*,ieee80211_key*);static void deleteKey(ieee80211com*,Node*,ieee80211_key*);static int newState(ieee80211com*,int,int);};
struct Keys{unsigned calls=0;int error=0;std::function<void()>during;
 int install(const ieee80211_key*k){assert(!k->k_priv);++calls;if(during)during();return error;}};
struct State{ieee80211com value;Node node;ItlBE201 hal{this};
 bool associated=true,closing=false,receiving=true,readyFlag=true,pendingTransition=false,authorized=false,transitioning=false;
 int desired=4,executingState=4;uint64_t executingGeneration=3;struct{uint8_t peer[6]{2,3,4,5,6,7};}bss;
 uint64_t transitionGeneration=3;unsigned pendingKeyDelete=0,pendingKeyInstall=0,keyDeferrals=0,keyDeferredFailures=0,keyInstalls=0;
 ieee80211_key installingKey{};unsigned installingSlot=5;ieee80211_key pendingKeys[5]{};uint64_t pendingKeyGenerations[5]{};uint8_t pendingKeyPeers[5][6]{};
 Timer timer;Timer*transitionTimer=&timer;Guard keyState;Keys keys;int failure=0,authError=0,scans=0;
 State(){value.ic_softc=&hal;value.ic_bss=&node;}ieee80211com*ic(){return &value;}
 int authorize(){if(!authError)authorized=true;return authError;}void publish(){}void publishLog(){}
HELPERS
};
int ItlBE201::newState(ieee80211com*ic,int next,int){auto s=((ItlBE201*)ic->ic_softc)->state;assert(next==1);++s->scans;s->pendingTransition=true;++s->transitionGeneration;s->clearPendingKeys();return 0;}
SETTER
DELETER
int submit(State&s,ieee80211_key&k){
 auto live=(k.k_flags&1)?&s.value.ic_nw_keys[k.k_id]:&s.node.ni_pairwise_key;
 *live=k;return ItlBE201::setKey(s.ic(),&s.node,&k);
}
ieee80211_key make(unsigned slot){ieee80211_key k;k.k_flags=slot?1:0;k.k_id=slot?slot-1:0;k.k_key[0]=uint8_t(slot+1);return k;}
int main(){unsigned cases=0;
 // Fast msg3 while RUN is queued or executing: queue now, install only
 // after that same transition has actually completed and published RUN.
 for(unsigned phase=0;phase<2;++phase){State s;auto p=make(0),g=make(1);
  s.associated=false;s.value.ic_state=IEEE80211_S_ASSOC;s.pendingTransition=!phase;s.transitioning=phase;
  assert(submit(s,p)==EBUSY&&submit(s,g)==EBUSY&&s.keys.calls==0&&s.pendingKeyInstall==3);
  s.pendingTransition=false;s.transitioning=false;s.associated=true;s.value.ic_state=IEEE80211_S_RUN;s.receiving=false;
  assert(!s.processPendingKeys()&&s.keys.calls==2&&s.node.ni_port_valid&&s.value.ups==1);++cases;
 }
 // Wrong phase, stale generation/AP, no accepted AID, failed RUN and closing
 // must never qualify an early key or open a port.
 for(unsigned kind=0;kind<10;++kind){State s;auto p=make(0);s.associated=false;s.value.ic_state=3;s.transitioning=true;
  if(kind==0)s.executingState=2;if(kind==1)++s.executingGeneration;if(kind==2)s.pendingTransition=true;
  if(kind==3)s.node.ni_associd=0;if(kind==4)++s.node.ni_bssid[0];if(kind==5)s.readyFlag=false;
  if(kind==6)s.closing=true;if(kind==7)s.value.ic_state=1;if(kind==8)s.receiving=false;
  if(kind==9){s.transitioning=false;s.pendingTransition=true;s.desired=2;}
  assert(submit(s,p)==ENXIO&&!s.pendingKeyInstall&&!s.keys.calls&&!s.value.ups);++cases;
 }
 for(unsigned kind=0;kind<3;++kind){State s;auto p=make(0);s.associated=false;s.value.ic_state=3;s.transitioning=true;
  assert(submit(s,p)==EBUSY);s.receiving=false;s.transitioning=false;
  if(kind==0)s.readyFlag=false;if(kind==1)++s.transitionGeneration;if(kind==2)s.closing=true;
  assert(s.processPendingKeys()==ECANCELED&&!s.keys.calls&&!s.value.ups);++cases;
 }
 // A GTK alone must not open a port when no PTK has been installed.
 {State s;auto g=make(1);assert(submit(s,g)==EBUSY);s.receiving=false;assert(!s.processPendingKeys()&&s.authorized&&!s.value.ups&&!s.node.ni_port_valid);++cases;}
 // Real msg3 sequence queues both PTK and GTK from within RX. Neither a
 // successful enqueue nor msg4 completion may publish an operational link.
 {State s;auto p=make(0),g=make(2);p.k_priv=(void*)0x1234;g.k_priv=(void*)0x5678;
 assert(submit(s,p)==EBUSY);assert(s.pendingKeyInstall==1&&s.keys.calls==0);
 assert(submit(s,g)==EBUSY);assert(s.pendingKeyInstall==5&&s.value.ups==0);
 p.k_key[0]=99;g.k_key[0]=88;assert(s.pendingKeys[0].k_key[0]==1&&s.pendingKeys[2].k_key[0]==3);
 assert(!s.pendingKeys[0].k_priv&&!s.pendingKeys[2].k_priv);
 assert(s.processPendingKeys()==0&&s.keys.calls==0);s.receiving=false;
 assert(s.processPendingKeys()==0&&s.keys.calls==2&&s.keyInstalls==2&&s.authorized&&s.node.ni_port_valid&&s.value.ups==1);
 assert(!s.pendingKeyInstall&&s.pendingKeys[0].k_key[0]==0&&s.pendingKeys[2].k_key[0]==0);++cases;}
 // Actual old EBUSY-without-work bug is caught by this admission invariant.
 for(unsigned slot=0;slot<5;++slot){State s;auto k=make(slot);assert(submit(s,k)==EBUSY);assert(s.pendingKeyInstall==(1u<<slot));s.clearPendingKeys();assert(!s.pendingKeyInstall&&!s.pendingKeys[slot].k_key[0]);++cases;}
 {State s;auto k=make(0);k.k_tsc=8;k.k_rsc[2]=9;assert(submit(s,k)==EBUSY);
 k.k_tsc=4;k.k_rsc[2]=11;assert(submit(s,k)==EBUSY);assert(s.pendingKeys[0].k_tsc==8&&s.pendingKeys[0].k_rsc[2]==11);
 k.k_key[1]=42;assert(submit(s,k)==ENOBUFS);assert(!s.pendingKeys[0].k_key[1]);++cases;}
 // No unsupported, closing, off-association or unarmed request is promised.
 for(unsigned flags:{4u,128u}){State s;auto k=make(0);k.k_flags=flags;assert(submit(s,k)==EOPNOTSUPP&&!s.pendingKeyInstall);++cases;}
 for(unsigned kind=0;kind<5;++kind){State s;auto k=make(0);if(kind==0)s.pendingTransition=true;if(kind==1)s.readyFlag=false;if(kind==2)s.transitionTimer=nullptr;if(kind==3)s.value.ic_state=1;if(kind==4)s.value.ic_bss=nullptr;assert(submit(s,k)==ENXIO&&!s.pendingKeyInstall);++cases;}
 // Cancellation/rebinding can happen while the command gate is released.
 for(unsigned kind=0;kind<6;++kind){State s;auto p=make(0),g=make(1);submit(s,p);submit(s,g);s.receiving=false;
 if(kind==0)++s.transitionGeneration;if(kind==1)s.node.ni_bssid[5]++;
 if(kind==2)s.pendingTransition=true;if(kind==3)s.closing=true;if(kind==4)s.readyFlag=false;if(kind==5)s.associated=false;
 assert(s.processPendingKeys()==ECANCELED&&s.keys.calls==0&&s.value.ups==0);++cases;}
 for(unsigned kind=0;kind<3;++kind){State s;auto p=make(0),g=make(1);submit(s,p);submit(s,g);s.receiving=false;
 s.keys.during=[&]{if(kind==0)++s.transitionGeneration;if(kind==1)s.node.ni_bssid[5]++;if(kind==2)s.readyFlag=false;};
 assert(s.processPendingKeys()==ECANCELED&&s.keys.calls==1&&!s.value.ups&&!s.node.ni_port_valid);++cases;}
 // A new generation's pending request survives an old command completion.
 {State s;auto p=make(0);submit(s,p);s.receiving=false;
 s.keys.during=[&]{++s.transitionGeneration;s.clearPendingKeys();s.receiving=true;auto g=make(2);assert(submit(s,g)==EBUSY);s.receiving=false;};
 assert(s.processPendingKeys()==ECANCELED&&s.pendingKeyInstall==4&&!s.value.ups);++cases;}
 for(int error:{EIO,ETIMEDOUT}){State s;auto p=make(0),g=make(1);submit(s,p);submit(s,g);s.receiving=false;s.keys.error=error;
 assert(s.processPendingKeys()==error&&s.keyDeferredFailures==1&&!s.pendingKeyInstall&&s.scans==1&&!s.value.ups);++cases;}
 {State s;auto p=make(0),g=make(1);submit(s,p);submit(s,g);s.receiving=false;s.authError=EIO;
 assert(s.processPendingKeys()==EIO&&s.scans==1&&!s.value.ups&&!s.authorized);++cases;}
 {State s;auto p=make(0);submit(s,p);ItlBE201::deleteKey(s.ic(),&s.node,&p);assert(!s.pendingKeyInstall&&!s.pendingKeys[0].k_key[0]);s.receiving=false;assert(!s.processPendingKeys()&&!s.keys.calls);++cases;}
 // Deletion during the actual command invalidates the association instead
 // of accepting an old completion; no in-flight secret survives completion.
 {State s;auto p=make(0);submit(s,p);s.receiving=false;
 s.keys.during=[&]{s.receiving=true;assert(submit(s,p)==ENOBUFS);s.receiving=false;ItlBE201::deleteKey(s.ic(),&s.node,&p);};
 assert(s.processPendingKeys()==ECANCELED&&s.scans==1&&!s.value.ups&&s.installingSlot==5&&!s.installingKey.k_key[0]);++cases;}
 // Reinstallation keeps the existing PN guard and does not issue a command.
 {State s;auto p=make(0);s.keyState.remember(0,p.k_key,77,p.k_rsc);submit(s,p);s.receiving=false;assert(!s.processPendingKeys()&&!s.keys.calls&&s.keyState.tx[0]==77&&s.node.ni_pairwise_key.k_tsc==77);++cases;}
 printf("PASS %u actual deferred-key lifecycle cases: RX-owned copies, completion, replay/PN, cancellation, command errors and recovery\n",cases);
}
'''.replace('HELPERS',helpers).replace('SETTER',setter).replace('DELETER',deleter)
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.cpp';p.write_text(code);exe=Path(d)/'test'
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
