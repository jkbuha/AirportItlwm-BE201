"""Run the actual scan entry against the wire builder and traffic sampler."""
from pathlib import Path
import os,subprocess,tempfile
r=Path(__file__).resolve().parents[1]
s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
method=s[s.index('    int startScan(){'):s.index('    int authorize(){')]
fixture=r'''
#include <cassert>
#include <cstdlib>
#include <cerrno>
#include <cstdio>
#include "itlwm/hal_iwx/be201_native/be201_wire.hpp"
#include "itlwm/hal_iwx/BE201ScanTraffic.hpp"
#include "itlwm/hal_iwx/BE201ScanEbs.hpp"
constexpr int IEEE80211_S_RUN=4,IEEE80211_MODE_AUTO=0;
bool allocationFails=false;unsigned allocations=0,frees=0;
void* IOMalloc(size_t n){if(allocationFails)return nullptr;++allocations;return malloc(n);}
void IOFree(void*p,size_t){++frees;free(p);}
uint64_t now=100000000000ULL;
void clock_get_uptime(uint64_t*t){*t=now;}
void absolutetime_to_nanoseconds(uint64_t t,uint64_t*out){*out=t;}
struct IC{int ic_state=IEEE80211_S_RUN;uint8_t ic_myaddr[6]={2,0,0,0,0,1};};
unsigned modes=0;int ieee80211_setmode(IC*,int){++modes;return 0;}
struct BE201Log{template<class...Args>static void append(const char*,Args...) {}};
struct State{
 be201_airport::ScanEbsPolicy scanEbsPolicy{};bool scanEbs=false,scanSuccessful=true;unsigned scanEbsRequests=0,scanEbsFallbacks=0;
 IC context;IC*ic(){return &context;}
 bool associated=true,authorized=true,scanning=false,scanAssociated=false,scanFragmented=false;
 unsigned scanRequests=0,associatedScanRequests=0,fragmentedScanRequests=0,scanFailures=0,commands=0;
 int commandResult=0;uint8_t nvm[488]{};bool readyFlag=true,closing=false,regulatoryRefreshing=false,regulatoryLarSupported=false;uint64_t transitionGeneration=1;void refreshRegulatory(){}be201::ScanRegulatory scanRegulatory;unsigned scanActiveChannels=0;be201_airport::ScanTraffic scanTraffic;
 struct{bool enabled=false,longDwell=false;unsigned channel=124;}survey;
 be201_scan::iwl_scan_req_umac_v18 captured{};
 void publish(){}void publishLog(){}
 int command(unsigned id,unsigned group,void*p,unsigned size){
  assert(id==13&&group==1&&size==sizeof captured);++commands;captured=*static_cast<decltype(captured)*>(p);return commandResult;
 }
'''+method+r'''
};
int main(){
 State s;s.nvm[7]=1;s.nvm[8]=3;s.nvm[12]=3;s.nvm[16]=3;s.nvm[24]=110;
 for(unsigned i=0;i<115;++i)s.nvm[28+4*i]=1;
 assert(!s.startScan()&&s.scanAssociated&&s.scanFragmented&&s.commands==1); // idle at selection; traffic may start immediately afterward
 assert(s.captured.scan_params.general_params.max_out_of_time[0]==44);
 assert(!s.startScan()&&s.commands==1); // no duplicate in-flight request
 s.scanning=false;s.scanTraffic.sample(now-1000000000ULL,0,0);s.scanTraffic.sample(now,131072,0);
 assert(!s.startScan()&&s.scanFragmented&&s.fragmentedScanRequests==2);
 auto &g=s.captured.scan_params.general_params;
 assert(g.flags==0x8ce&&g.num_of_fragments[0]==3&&g.max_out_of_time[0]==44&&g.suspend_time[0]==95);
 s.scanning=false;s.survey.enabled=true;
 assert(!s.startScan()&&!s.scanFragmented&&s.captured.scan_params.channel_params.count==1);
 s.scanning=false;s.survey.longDwell=true;
 assert(!s.startScan()&&g.passive_dwell[0]==220&&g.max_out_of_time[0]==240&&!g.num_of_fragments[0]);
 s.scanning=false;s.survey.enabled=false;now+=2000000000ULL;
 assert(!s.startScan()&&s.scanFragmented); // idle expiry must not remove connected-link latency protection
 s.scanning=false;s.scanTraffic.busyNs=now;s.authorized=false;
 assert(!s.startScan()&&!s.scanAssociated&&!s.scanFragmented&&!g.max_out_of_time[0]);
 s.scanning=false;s.authorized=true;s.context.ic_state=1;
 assert(!s.startScan()&&!s.scanAssociated&&!s.scanFragmented&&modes==1);
 s.scanning=false;s.context.ic_state=IEEE80211_S_RUN;s.commandResult=5;
 assert(s.startScan()==5&&!s.scanning&&s.scanFailures==1);
 allocationFails=true;unsigned count=s.commands;
 assert(s.startScan()==ENOMEM&&s.commands==count&&allocations==frees);
 allocationFails=false;s.commandResult=0;s.scanning=false;s.associated=s.authorized=true;
 s.context.ic_state=IEEE80211_S_RUN;
 uint8_t reg[24+110*4]{};reg[4]='B';reg[5]='G';reg[16]=16;reg[20]=110;
 for(unsigned i=0;i<110;++i){reg[24+4*i]=9;s.nvm[28+4*i]=9;}
 assert(s.scanRegulatory.load({reg,sizeof reg},9));
 assert(!s.startScan()&&s.scanActiveChannels==50&&g.flags==0xce);
 assert(s.captured.scan_params.probe_params.preq.band_data[0].len==16);
 s.scanning=false;s.scanRegulatory.reset();
 assert(!s.startScan()&&!s.scanActiveChannels&&g.flags==0x8ce);
 puts("Actual scan entry: idle-before-traffic and busy fragmentation, initial/survey exclusions, ABI bytes, duplicate guard and failure cleanup passed");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(fixture)
 subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'),check=True)
