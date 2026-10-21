#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
a=s.index('IOReturn ItlBE201::setHTMode(');b=s.index('unsigned ItlBE201::getDataRateHalfMbps()',a)
methods=s[a:b]
a=s.index("IOReturn ItlBE201::setWidthMode(");b=s.index("IOReturn ItlBE201::setReceiveAggregation(",a);methods+=s[a:b]
a=s.index('void ItlBE201::watchdog(');b=s.index('int ItlBE201::ioctl(',a);watchdog=s[a:b]
pre=r'''#include <cassert>
#include "itlwm/hal_iwx/BE201ScanTraffic.hpp"
#include <cstdint>
#include <cstdio>
#include "itlwm/hal_iwx/BE201HT.hpp"
namespace be201_airport{inline unsigned nvm40Offset(const unsigned char*,unsigned,unsigned ch){return ch>14?1:0;}}
using IOReturn=int;constexpr int kIOReturnNotReady=1,kIOReturnBusy=2,kIOReturnSuccess=0,kIOReturnError=3,kIOReturnUnsupported=4,IEEE80211_S_SCAN=1,IEEE80211_F_DESBSSID=1;
struct OSObject{virtual ~OSObject()=default;};struct ItlBE201;
struct _ifnet{void*if_softc;};
struct Gate{template<class F>int runAction(F f,void*a){return f(nullptr,a,nullptr,nullptr,nullptr);}};
uint64_t uptime=100;void clock_get_uptime(uint64_t*p){*p=uptime;}void absolutetime_to_nanoseconds(uint64_t x,uint64_t*p){*p=x;}
struct IC{struct{_ifnet ac_if;}ic_ac;unsigned ic_flags=0;unsigned char ic_des_bssid[6]{};};
void ieee80211_watchdog(_ifnet*){}
struct BE201Log{template<class...T>static void append(const char*,T...) {}};
struct State{void pollLinkParameters(uint64_t){};be201_airport::ScanTraffic scanTraffic{};uint64_t rxDataBytes=0;unsigned txFrames=0;bool firmwareReorder=false;uint64_t reorderTrialDeadline=0;void applyFirmwareReorder(bool enabled){firmwareReorder=enabled;reorderTrialDeadline=0;}struct {bool enabled=false;void stop(){enabled=false;}}survey;uint64_t surveyDeadline=0;bool vhtRequested=false,vhtPeerEligible=false,readyFlag=true,closing=false,transitioning=false,scanning=false,pendingTransition=false,htEnabled=false,width40Enabled=false,authorized=false,associated=true;
 be201_airport::WidthTrialPeer widthPeer{};unsigned char nvm[488]{};void releaseWidthPeer(){widthPeer.active=false;}
 uint64_t htTrialDeadline=0;unsigned nvm40Channels=28;unsigned configured=0,published=0;struct{unsigned char peer[6]={2,0,0,0,0,1};unsigned channel=124;struct{bool enabled=false;}ht;}bss;
 void configureChannels(){++configured;}void publish(){++published;}void publishLog(){}
};
struct ItlBE201:OSObject{State*state=nullptr;Gate gate;IC com;unsigned requests=0;
 Gate*getMainCommandGate(){return &gate;}IOReturn setHTMode(bool);IOReturn setWidthMode(bool);IOReturn confirmHTMode();static void watchdog(_ifnet*);
 static int newState(IC*ic,int next,int){assert(next==IEEE80211_S_SCAN);auto self=static_cast<ItlBE201*>(ic->ic_ac.ac_if.if_softc);++self->requests;return 0;}
};
'''
main=r'''
int main(){ItlBE201 h;State state;h.com.ic_ac.ac_if.if_softc=&h;
assert(h.setHTMode(true)==kIOReturnNotReady);h.state=&state;
state.firmwareReorder=true;state.reorderTrialDeadline=uptime;ItlBE201::watchdog(&h.com.ic_ac.ac_if);assert(!state.firmwareReorder&&!state.reorderTrialDeadline);
state.surveyDeadline=uptime;state.survey.enabled=true;ItlBE201::watchdog(&h.com.ic_ac.ac_if);assert(!state.survey.enabled&&!state.surveyDeadline);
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
// Reproduce automatic 2.4 GHz cancellation leaving an HT40 deadline armed.
assert(h.setHTMode(true)==0);assert(h.confirmHTMode()==0);
assert(h.setWidthMode(true)==0&&state.width40Enabled&&state.htTrialDeadline);
state.width40Enabled=false;state.bss.channel=1;
assert(h.setWidthMode(false)==0&&!state.htTrialDeadline);
uptime+=120000000000ULL;ItlBE201::watchdog(&h.com.ic_ac.ac_if);assert(state.htEnabled);
assert(h.setWidthMode(true)==kIOReturnUnsupported&&!state.width40Enabled);
state.bss.channel=124;assert(h.setWidthMode(true)==0);
state.scanning=true;uptime=state.htTrialDeadline;ItlBE201::watchdog(&h.com.ic_ac.ac_if);
assert(state.htTrialDeadline&&state.width40Enabled&&state.htEnabled);
state.scanning=false;ItlBE201::watchdog(&h.com.ic_ac.ac_if);
assert(!state.htTrialDeadline&&!state.width40Enabled&&state.htEnabled);
assert(h.setHTMode(false)==0&&!state.htEnabled);
state.htEnabled=true;state.vhtRequested=state.vhtPeerEligible=true;
assert(h.setWidthMode(true)==kIOReturnUnsupported);
assert(h.setWidthMode(false)==0&&!state.vhtRequested&&!state.vhtPeerEligible&&!state.width40Enabled&&state.htEnabled);
puts("PASS VHT width20 recovery, width restoration after automatic narrowing, unsupported-band rejection, busy watchdog retry; HT trial/switch/watchdog: busy rejection, HT40 fallback to HT20, initial HT fallback to legacy despite authorization, explicit confirmation and no redundant restart");}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'trial.cpp';p.write_text(pre+methods+watchdog+main);exe=Path(d)/'trial'
 subprocess.run(['c++','-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
