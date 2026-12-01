#!/usr/bin/env python3
"""Exercise the real gated dispatcher with command-wait reentrancy injected."""
from pathlib import Path
import os,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
s=(root/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text();a=s.index('    static void runTransition(');b=s.index('\n    void resumeOutput()',a);method=s[a:b]
source=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cerrno>
#include <functional>
#include <vector>
using ieee80211_state=int;
constexpr int IEEE80211_S_SCAN=1,IEEE80211_S_AUTH=2,IEEE80211_S_RUN=4,IEEE80211_CIPHER_CCMP=3,IEEE80211_KEY_GROUP=1;
struct OSObject{};struct IOTimerEventSource{};
struct ieee80211_key{unsigned k_cipher=0,k_id=0,k_flags=0;};
struct BE201Log{template<class... A>static void append(const char*,A...){};};
template<class... A>void IOLog(const char*,A...){}
struct State;struct ItlBE201:OSObject{State*state;};
struct Gate{void commandWakeup(bool*){}};
struct Timer{unsigned calls=0;void setTimeoutMS(int){++calls;}};
struct Keys{unsigned calls=0;int error=0;std::function<void()> hook;
 int remove(ieee80211_key*){++calls;if(hook){auto f=hook;hook=nullptr;f();}return error;}};
struct KeyState{void remove(unsigned){}};
struct Ic{int ic_state=4;};
struct State{
 bool transitioning=false,closing=false,pendingTransition=false,pendingBackground=false,contextDirty=false;
 unsigned pendingKeyDelete=0,pendingKeyInstall=0;uint64_t transitionGeneration=1,executingGeneration=0;
 int desired=2,desiredArgument=-1,executingState=0,executingArgument=0,failure=0;
 Keys keys;KeyState keyState;Ic controller;Timer timer;Timer*transitionTimer=&timer;Gate commandGate;
 std::vector<int> transitions;unsigned scans=0,rxBAStart=0,rxBAStop=0;
 void completeWCLMacRestart(int,uint64_t,int,bool){}
 int processPendingKeys(){return 0;}
 void processLinkParameters(){}
 void processRxBA(){rxBAStart=rxBAStop=0;}
 Ic*ic(){return &controller;}Gate*gate(){return &commandGate;}
 void publish(){}void publishLog(){}
 int transition(int n,int){transitions.push_back(n);return 0;}
 int startScan(){++scans;return 0;}
'''+method+r'''
};
int main(){
 {
 State s;ItlBE201 h;h.state=&s;s.pendingTransition=true;s.pendingKeyDelete=1;
 s.keys.hook=[&]{s.desired=1;s.pendingTransition=true;++s.transitionGeneration;};
 State::runTransition(&h,nullptr);
 assert(s.pendingTransition && s.transitions.empty() && s.failure==0 && s.timer.calls==1);
 State::runTransition(&h,nullptr);assert(s.transitions.size()==1 && s.transitions[0]==1);
 }
 {
 State s;ItlBE201 h;h.state=&s;s.contextDirty=true;s.pendingTransition=true;s.desired=1;
 s.pendingKeyDelete=31;s.keys.error=EIO;State::runTransition(&h,nullptr);
 assert(s.keys.calls==0 && s.failure==0 && s.transitions.size()==1 && s.transitions[0]==1);
 }
 {
 State s;ItlBE201 h;h.state=&s;s.pendingKeyDelete=1;
 s.keys.hook=[&]{s.pendingBackground=true;};State::runTransition(&h,nullptr);
 assert(s.pendingBackground && s.scans==0 && s.timer.calls==1);
 State::runTransition(&h,nullptr);assert(!s.pendingBackground && s.scans==1);
 }
 puts("PASS actual transition dispatcher: reentrant AP change, reset/key cleanup, newly queued background scan");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(source)
 subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-fsanitize=address,undefined','-g',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0');subprocess.run([str(p/'test')],env=env,check=True)
