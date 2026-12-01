"""Exercise the actual gated link updater with command-wait/AP-change injection."""
from pathlib import Path
import os,subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
methods=s[s.index('    be201_airport::LinkParameters selectedLinkParameters()'):s.index('    bool copyBss(')]
setter=s[s.index('IOReturn ItlBE201::setLinkLegacyTrial('):s.index('IOReturn ItlBE201::setFirmwareReorder(')]
fixture=r'''
#include "itlwm/hal_iwx/BE201NativeBss.hpp"
#include <cassert>
#include <cerrno>
#include <functional>
#include <cstdio>
#include <initializer_list>
using IOReturn=int;struct OSObject{};
constexpr int kIOReturnNotReady=1,kIOReturnBusy=2,kIOReturnSuccess=0,IEEE80211_S_RUN=4,IEEE80211_NODE_QOS=1,IEEE80211_F_USEPROT=2;
uint64_t now=100000000000ULL;void clock_get_uptime(uint64_t*p){*p=now;}void absolutetime_to_nanoseconds(uint64_t n,uint64_t*p){*p=n;}
struct Ac{unsigned ac_ecwmin,ac_ecwmax,ac_aifsn,ac_txoplimit;};
struct Node{unsigned ni_flags=1,ni_htop1=3;unsigned char ni_bssid[6]={2,6,7,8,9,10};};
struct IC{unsigned ic_flags=0;int ic_state=4;Node node;Node *ic_bss=&node;Ac ic_edca_ac[4]={{4,10,3,0},{4,10,7,0},{3,4,2,94},{2,3,2,47}};};
struct Timer{unsigned calls=0;void setTimeoutMS(int){++calls;}};
struct BE201Log{template<class...A>static void append(const char*,A...){};};
struct Gate{template<class F>int runAction(F f,void*a){return f(nullptr,a,nullptr,nullptr,nullptr);}};
struct State{
 bool readyFlag=true,closing=false,associated=true,authorized=true,transitioning=false,pendingTransition=false,pendingBackground=false,scanning=false,width40Enabled=false;
 be201_airport::LinkParameters appliedLink{},attemptedLink{};
 bool linkAppliedValid=false,linkAttemptValid=false,linkLegacyTrial=false,pendingLinkParameters=false;
 uint64_t linkTrialDeadline=0,transitionGeneration=1;unsigned linkUpdates=0,linkFailures=0,linkStaleCompletions=0;int linkLastResult=0;
 IC local;Timer timer,*transitionTimer=&timer;IC*ic(){return &local;}void publish(){}void publishLog(){}
 be201_airport::Bss bss{{2,1,2,3,4,5},{2,6,7,8,9,10},108,1,100,1,0xff0,0x150,false,true};
 unsigned commands=0;int result=0;std::function<void()> hook;be201_mac::iwl_link_config_cmd last{};
 State(){unsigned char mcs[2]={255,255};bss.ht=be201_airport::ht20Profile(mcs,2,0x2c,0);}
 int command(unsigned opcode,unsigned group,const void*p,unsigned bytes){
  assert(opcode==9&&group==3&&bytes==sizeof(last));++commands;last=*static_cast<const decltype(last)*>(p);assert(last.modify_mask==0xc);
  if(hook){auto h=hook;hook=nullptr;h();}return result;
 }
'''+methods+r'''
};
struct ItlBE201{using State=::State;State*state=nullptr;Gate gate;Gate*getMainCommandGate(){return &gate;}IOReturn setLinkLegacyTrial(bool);};
'''+setter+r'''
int main(){
 State s;ItlBE201 h;assert(h.setLinkLegacyTrial(true)==kIOReturnNotReady);h.state=&s;
 s.pollLinkParameters(now);assert(s.pendingLinkParameters);s.processLinkParameters();assert(s.commands==1&&s.linkUpdates==1&&s.linkAppliedValid&&s.last.ac[1].aifsn==3&&s.last.protection_flags==6);
 s.pollLinkParameters(now);assert(!s.pendingLinkParameters);s.processLinkParameters();assert(s.commands==1);
 s.local.ic_edca_ac[0].ac_aifsn=4;s.pollLinkParameters(now);s.processLinkParameters();assert(s.last.ac[1].aifsn==4&&s.commands==2);
 s.local.ic_edca_ac[0].ac_aifsn=5;s.hook=[&]{s.local.ic_edca_ac[0].ac_aifsn=6;};s.pollLinkParameters(now);s.processLinkParameters();assert(s.appliedLink.ac[0].aifsn==5);
 s.pollLinkParameters(now);s.processLinkParameters();assert(s.appliedLink.ac[0].aifsn==6);
 s.result=EIO;s.local.ic_edca_ac[0].ac_aifsn=7;s.pollLinkParameters(now);s.processLinkParameters();assert(!s.linkAppliedValid&&s.linkFailures==1);
 unsigned count=s.commands;s.pollLinkParameters(now);s.processLinkParameters();assert(s.commands==count);assert(h.setLinkLegacyTrial(true)==kIOReturnBusy);
 s.result=0;s.local.ic_edca_ac[0].ac_aifsn=8;s.pollLinkParameters(now);s.processLinkParameters();assert(s.linkAppliedValid&&!s.linkLastResult);
 s.local.ic_edca_ac[0].ac_aifsn=9;s.hook=[&]{++s.transitionGeneration;};s.pollLinkParameters(now);s.processLinkParameters();assert(s.linkStaleCompletions==1&&s.appliedLink.ac[0].aifsn==8);
 Node other;s.hook=[&]{other.ni_bssid[5]=11;s.local.ic_bss=&other;};s.pollLinkParameters(now);s.processLinkParameters();assert(s.linkStaleCompletions==2);s.local.ic_bss=&s.local.node;
 for(bool*busy:{&s.scanning,&s.transitioning,&s.pendingTransition,&s.pendingBackground,&s.width40Enabled}){
  *busy=true;assert(h.setLinkLegacyTrial(true)==kIOReturnBusy);*busy=false;
 }
 assert(h.setLinkLegacyTrial(true)==0&&s.linkTrialDeadline==now+60000000000ULL);s.processLinkParameters();assert(s.appliedLink.legacy&&s.last.ac[1].aifsn==2&&!s.last.protection_flags);
 now=s.linkTrialDeadline-1;s.pollLinkParameters(now);assert(s.linkLegacyTrial);
 ++now;s.pollLinkParameters(now);assert(!s.linkLegacyTrial&&!s.linkTrialDeadline);s.processLinkParameters();assert(!s.appliedLink.legacy&&s.last.ac[1].aifsn==9&&s.last.protection_flags==6);
 assert(h.setLinkLegacyTrial(true)==0);s.processLinkParameters();s.scanning=true;
 assert(h.setLinkLegacyTrial(false)==0&&!s.linkLegacyTrial&&!s.linkTrialDeadline);s.processLinkParameters();assert(s.appliedLink.legacy);
 s.scanning=false;s.pollLinkParameters(now);s.processLinkParameters();assert(!s.appliedLink.legacy);
 puts("Actual link updater: coalescing, ACKs, failure latch, AP-change/reentrancy, trial guards, 60s fallback and busy restoration passed");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(fixture)
 subprocess.run(['c++','-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'),check=True)
