"""Exercise actual native backgroundScan entry with cache/roaming state combinations."""
from pathlib import Path
import os,subprocess,tempfile
r=Path(__file__).resolve().parents[1]
s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text();a=s.index('int ItlBE201::backgroundScan(');b=s.index('\nUInt32 ItlBE201::supportedFeatures()',a)
method=s[a:b]
fixture=r'''
#include <cassert>
#include "itlwm/hal_iwx/BE201ScanTraffic.hpp"
#include <cstdint>
#include <cerrno>
#include <cstdio>
constexpr unsigned IEEE80211_F_DISABLE_BG_AUTO_CONNECT=1;
constexpr int IEEE80211_S_RUN=4;
uint64_t now=100000000000ULL;
void clock_get_uptime(uint64_t*t){*t=now;}
void absolutetime_to_nanoseconds(uint64_t t,uint64_t*out){*out=t;}
struct Timer{unsigned calls=0;void setTimeoutMS(unsigned){++calls;}};
struct State{be201_airport::ScanTraffic scanTraffic{};unsigned trafficScanDeferred=0;struct {bool enabled=false;}survey;bool readyFlag=true,associated=true,authorized=true,pendingBackground=false;unsigned cacheScanRequests=0,roamScanRequests=0,cacheScanReused=0,published=0;uint64_t lastScanCompletedNs=90000000000ULL;Timer timer,*transitionTimer=&timer;void publish(){++published;}};
struct ieee80211com{void*ic_softc;unsigned ic_flags=1;int ic_state=4;void*ic_bss=this;bool healthy=true;bool(*ic_node_checkrssi)(ieee80211com*,void*)=[](ieee80211com*c,void*){return c->healthy;};};
struct ItlBE201{State*state;static int backgroundScan(ieee80211com*);};
'''+method+r'''
int main(){
 State s;ItlBE201 h{&s};ieee80211com ic;ic.ic_softc=&h;
 assert(ItlBE201::backgroundScan(&ic)==EBUSY&&!s.pendingBackground&&!s.timer.calls&&s.cacheScanReused==1);
 // Repeated UI/cache refreshes reuse the completed cache, never schedule hardware.
 for(unsigned n=0;n<100;++n)assert(ItlBE201::backgroundScan(&ic)==EBUSY);
 assert(s.cacheScanReused==101&&!s.timer.calls);
 s.survey.enabled=true;assert(!ItlBE201::backgroundScan(&ic)&&s.pendingBackground&&s.timer.calls==1);s.survey.enabled=false;s.pendingBackground=false;s.timer.calls=0;
 // Genuine roaming and weak cache requests must not be starved.
 ic.ic_flags=0;assert(!ItlBE201::backgroundScan(&ic)&&s.pendingBackground&&s.roamScanRequests==1);
 s.pendingBackground=false;ic.ic_flags=1;ic.healthy=false;
 assert(!ItlBE201::backgroundScan(&ic)&&s.pendingBackground);
 s.pendingBackground=false;ic.healthy=true;now=120000000000ULL;
 assert(!ItlBE201::backgroundScan(&ic)&&s.pendingBackground); // exact freshness boundary
 // Bulk traffic only extends healthy cache freshness to a bounded 60 seconds.
 s.pendingBackground=false;s.lastScanCompletedNs=90000000000ULL;
 s.scanTraffic.sample(now-1000000000ULL,0,0);s.scanTraffic.sample(now,131072,0);
 assert(ItlBE201::backgroundScan(&ic)==EBUSY && !s.pendingBackground && s.trafficScanDeferred==1);
 now=150000000000ULL;s.scanTraffic.sample(now-1000000000ULL,131072,0);s.scanTraffic.sample(now,262144,0);
 assert(!ItlBE201::backgroundScan(&ic)&&s.pendingBackground); // hard maximum, despite load
 s.pendingBackground=false;now=120000000000ULL;s.scanTraffic.busyNs=now;
 ic.healthy=false;assert(!ItlBE201::backgroundScan(&ic)&&s.pendingBackground);
 s.pendingBackground=false;ic.healthy=true;ic.ic_flags=0;
 assert(!ItlBE201::backgroundScan(&ic)&&s.pendingBackground);
 s.pendingBackground=false;ic.ic_flags=1;s.scanTraffic.busyNs=now-2000000000ULL;
 assert(!ItlBE201::backgroundScan(&ic)&&s.pendingBackground); // idle again
 s.pendingBackground=false;s.lastScanCompletedNs=0;
 assert(!ItlBE201::backgroundScan(&ic)&&s.pendingBackground); // no cache
 s.readyFlag=false;assert(ItlBE201::backgroundScan(&ic)==ENXIO);
 puts("Actual background entry: fresh healthy cache reused; weak, roaming, expired and absent cache scans proceed");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(fixture)
 subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'),check=True)
# Firmware request has its own all-band channel list; RUN scan must retain ERP/mode.
scan=s[s.index('    int startScan()'):s.index('    int authorize()')]
assert 'if(ic()->ic_state!=IEEE80211_S_RUN)' in scan
