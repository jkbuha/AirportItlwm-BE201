#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
a=s.index('IOReturn ItlBE201::setHTMode(');b=s.index('unsigned ItlBE201::getDataRateHalfMbps()',a)
methods=s[a:b]
a=s.index('void ItlBE201::watchdog(');b=s.index('int ItlBE201::ioctl(',a);watchdog=s[a:b]
pre=r'''#include <cassert>
#include <cstdint>
#include <cstdio>
using IOReturn=int;constexpr int kIOReturnNotReady=1,kIOReturnBusy=2,kIOReturnSuccess=0,kIOReturnError=3,IEEE80211_S_SCAN=1;
struct OSObject{virtual ~OSObject()=default;};struct ItlBE201;
struct _ifnet{void*if_softc;};
struct Gate{template<class F>int runAction(F f,void*a){return f(nullptr,a,nullptr,nullptr,nullptr);}};
uint64_t uptime=100;void clock_get_uptime(uint64_t*p){*p=uptime;}void absolutetime_to_nanoseconds(uint64_t x,uint64_t*p){*p=x;}
struct IC{struct{_ifnet ac_if;}ic_ac;};
void ieee80211_watchdog(_ifnet*){}
struct BE201Log{template<class...T>static void append(const char*,T...) {}};
struct State{bool readyFlag=true,closing=false,transitioning=false,scanning=false,pendingTransition=false,htEnabled=false,width40Enabled=false,authorized=false;
 uint64_t htTrialDeadline=0;unsigned configured=0,published=0;struct{struct{bool enabled=false;}ht;}bss;
 void configureChannels(){++configured;}void publish(){++published;}void publishLog(){}
};
struct ItlBE201:OSObject{State*state=nullptr;Gate gate;IC com;unsigned requests=0;
 Gate*getMainCommandGate(){return &gate;}IOReturn setHTMode(bool);IOReturn confirmHTMode();static void watchdog(_ifnet*);
 static int newState(IC*ic,int next,int){assert(next==IEEE80211_S_SCAN);auto self=static_cast<ItlBE201*>(ic->ic_ac.ac_if.if_softc);++self->requests;return 0;}
};
'''
main=r'''
int main(){ItlBE201 h;State state;h.com.ic_ac.ac_if.if_softc=&h;
assert(h.setHTMode(true)==kIOReturnNotReady);h.state=&state;
state.scanning=true;assert(h.setHTMode(true)==kIOReturnBusy&&!state.htEnabled);state.scanning=false;
assert(h.setHTMode(true)==0&&state.htEnabled&&state.htTrialDeadline==uptime+60000000000ULL&&h.requests==1);
assert(h.confirmHTMode()==kIOReturnNotReady);
// Authentication alone does NOT cancel the fallback: datapath needs confirmation.
state.authorized=true;state.bss.ht.enabled=true;
uptime=state.htTrialDeadline-1;ItlBE201::watchdog(&h.com.ic_ac.ac_if);assert(state.htEnabled);
++uptime;ItlBE201::watchdog(&h.com.ic_ac.ac_if);assert(!state.htEnabled&&!state.htTrialDeadline&&h.requests==2);
assert(h.setHTMode(true)==0);assert(h.confirmHTMode()==0&&!state.htTrialDeadline);
uptime+=120000000000ULL;ItlBE201::watchdog(&h.com.ic_ac.ac_if);assert(state.htEnabled);
assert(h.setHTMode(false)==0&&!state.htEnabled);unsigned count=h.requests;assert(h.setHTMode(false)==0&&h.requests==count);
puts("PASS actual HT trial/switch/watchdog: busy rejection, automatic legacy fallback despite authorization, explicit confirmation and no redundant restart");}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'trial.cpp';p.write_text(pre+methods+watchdog+main);exe=Path(d)/'trial'
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
