"""Exercise actual scan selection/completion and the embedded firmware capabilities."""
from pathlib import Path
import os,re,subprocess,tempfile,zlib
r=Path(__file__).resolve().parents[1]
s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
methods=s[s.index('    int startScan(){'):s.index('    int authorize(){')]
methods+=s[s.index('    void scanCompleteStatus('):s.index('    bool takeCommand(')]
header=(r/'itlwm/hal_iwx/BE201NativeEngineCallbacks.hpp').read_text()
compat=header[header.index('    virtual void scanCompleteStatus('):header.index('    virtual bool takeCommand(')]
engine=(r/'itlwm/hal_iwx/BE201NativeEngine.hpp').read_text()
a=engine.index('                            if (booted && packet[4]==0x0f');b=engine.index('                            if(booted && packet[4]==0xc5',a)
dispatch=engine[a:b]
fixture=r'''
#include <cassert>
#include <cstdlib>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include "itlwm/hal_iwx/BE201ScanEbs.hpp"
#include "itlwm/hal_iwx/BE201ScanTraffic.hpp"
using IOReturn=int;constexpr int kIOReturnSuccess=0,IEEE80211_S_RUN=4,IEEE80211_MODE_AUTO=0;
struct OSObject{};
struct Gate{template<class F>int runAction(F f,void*a){return f(nullptr,a,nullptr,nullptr,nullptr);}};
void*IOMalloc(size_t n){return malloc(n);}void IOFree(void*p,size_t){free(p);}
uint64_t now=100000000000ULL;
void clock_get_uptime(uint64_t*t){*t=now;}void absolutetime_to_nanoseconds(uint64_t t,uint64_t*out){*out=t;}
struct IC{int ic_state=IEEE80211_S_RUN;uint8_t ic_myaddr[6]={2,0,0,0,0,1};struct{int ac_if=0;}ic_ac;};
int ieee80211_setmode(IC*,int){return 0;}unsigned endings=0;void ieee80211_end_scan(int*){++endings;}
struct BE201Log{template<class...Args>static void append(const char*,Args...) {}};
struct CallbackBase{virtual void scanComplete()=0;
'''+compat+r'''
};
struct State:CallbackBase{
 Gate gateValue;Gate*gate(){return &gateValue;}IC context;IC*ic(){return &context;}
 bool associated=true,authorized=true,scanning=false,scanAssociated=false,scanFragmented=false,scanEbs=false,scanSuccessful=true;
 uint64_t lastScanCompletedNs=0;
 unsigned scanRequests=0,associatedScanRequests=0,fragmentedScanRequests=0,scanFailures=0,scanCompletions=0;
 unsigned scanEbsRequests=0,scanEbsFallbacks=0,scanForeignCompletions=0,lastScanStatus=0,lastScanEbsStatus=3;
 int commandResult=0;uint8_t nvm[488]{};bool readyFlag=true,closing=false,regulatoryRefreshing=false,regulatoryLarSupported=false;uint64_t transitionGeneration=1;void refreshRegulatory(){}be201::ScanRegulatory scanRegulatory;unsigned scanActiveChannels=0;be201_airport::ScanTraffic scanTraffic;be201_airport::ScanEbsPolicy scanEbsPolicy;
 struct{bool enabled=false,longDwell=false;unsigned channel=124;}survey;
 be201_scan::iwl_scan_req_umac_v18 captured{};
 void publish(){}void publishLog(){}
 int command(unsigned,unsigned,void*p,unsigned){captured=*static_cast<decltype(captured)*>(p);return commandResult;}
'''+methods+r'''
};
struct Legacy:CallbackBase{unsigned calls=0;void scanComplete()override{++calls;}};
void dispatch(bool booted,uint8_t *packet,unsigned length,CallbackBase &callbacks){
'''+dispatch+r'''
}
int main(int argc,char**argv){
 Legacy old;uint8_t packet[24]{};packet[4]=0x0f;packet[5]=1;
 dispatch(false,packet,20,old);assert(!old.calls);
 dispatch(true,packet,20,old);assert(old.calls==1); // actual default callback preserves legacy clients
 packet[4]=0xff;dispatch(true,packet,20,old);assert(old.calls==1);

 assert(argc==2);std::ifstream input(argv[1],std::ios::binary);std::vector<uint8_t>image{std::istreambuf_iterator<char>(input),{}};
 auto caps=be201_airport::scanEbsCaps({image.data(),image.size()});assert(caps.supported&&caps.fragmented);
 State s;s.scanEbsPolicy.reset(caps);s.nvm[7]=1;s.nvm[8]=3;s.nvm[12]=3;s.nvm[16]=3;s.nvm[24]=110;
 for(unsigned i=0;i<115;++i)s.nvm[28+4*i]=1;
 assert(!s.startScan()&&!s.scanEbs&&!s.captured.scan_params.channel_params.flags);
 uint8_t complete[16]{};complete[6]=1;complete[7]=3;
 s.scanCompleteStatus(complete,16);assert(!s.scanning&&s.scanEbsPolicy.warm&&s.lastScanCompletedNs==now&&endings==1);
 assert(!s.startScan()&&s.scanEbs&&s.captured.scan_params.channel_params.flags==0x2f&&s.scanEbsRequests==1);
 complete[0]=1;s.scanCompleteStatus(complete,16);
 assert(s.scanning&&s.scanForeignCompletions==1&&endings==1&&!s.scanEbsPolicy.failed);
 complete[0]=0;complete[7]=0;s.scanCompleteStatus(complete,16);assert(!s.scanning&&!s.scanEbsPolicy.failed&&endings==2);
 s.scanTraffic.busyNs=now;assert(!s.startScan()&&s.scanFragmented&&s.captured.scan_params.channel_params.flags==0x2f);
 complete[7]=1;s.scanCompleteStatus(complete,16);
 assert(s.scanEbsPolicy.failed&&s.scanEbsFallbacks==1&&endings==3);
 assert(!s.startScan()&&!s.scanEbs&&!s.captured.scan_params.channel_params.flags);
 complete[7]=0;s.scanCompleteStatus(complete,16);assert(s.scanEbsPolicy.failed); // no premature re-enable
 s.scanEbsPolicy.reset(caps);complete[7]=3;assert(!s.startScan()&&!s.scanEbs);s.scanCompleteStatus(complete,16);
 assert(!s.startScan()&&s.scanEbs);auto fresh=s.lastScanCompletedNs;now+=1000000000ULL;
 complete[6]=2;s.scanCompleteStatus(complete,16);assert(s.scanEbsPolicy.failed&&s.lastScanCompletedNs==fresh&&s.scanFailures==1);
 assert(!s.startScan());s.scanCompleteStatus(nullptr,0);assert(!s.scanning&&s.lastScanCompletedNs==fresh&&s.scanFailures==2);
 s.scanEbsPolicy.reset(caps);s.scanEbsPolicy.warm=true;
 s.survey.enabled=true;assert(!s.startScan()&&!s.scanEbs);s.scanComplete();s.survey.enabled=false;
 s.authorized=false;assert(!s.startScan()&&!s.scanEbs);s.scanComplete();s.authorized=true;
 s.commandResult=5;assert(s.startScan()==5&&s.scanEbsPolicy.failed&&!s.scanning);
 puts("Actual scan entry/completion: embedded capabilities, cold full scan, EBS flags, fragmentation, foreign UID, failure latch, failed-cache freshness, survey/initial exclusions and command rejection passed");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(fixture)
 raw=zlib.decompress(bytes(int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{2})',(r/'itlwm/hal_iwx/be201_native/firmware106.inc').read_text())))
 (p/'firmware.bin').write_bytes(raw)
 subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test'),str(p/'firmware.bin')],env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'),check=True)
