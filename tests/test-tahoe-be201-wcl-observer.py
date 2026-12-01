"""Compile actual passive observer and actual WCL dispatch with bounded mocks."""
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'AirportItlwm/WCL/WCL.cpp').read_text()
def method(start,end):
 a=s.index(start);return s[a:s.index(end,a)]
observer=method('void AirportItlwmSkywalkInterface::recordBE201WCL(', '\nstruct AirportItlwmSkywalkInterface::CountryUpdate')
dispatch=method('IOReturn AirportItlwmSkywalkInterface::wclCommand(', '\nIOReturn AirportItlwmSkywalkInterface::setWCL_SCAN_REQ')
code=r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>
#include <map>
#define __MAC_26_0 260000
#define __IO80211_TARGET TARGET
#define OSDynamicCast(T,p) dynamic_cast<T*>(p)
using IOReturn=int32_t;
constexpr IOReturn kIOReturnSuccess=0,kIOReturnNotReady=-1,kIOReturnUnsupported=-2,kIOReturnAborted=-3;
struct OSObject{virtual ~OSObject()=default;};
struct OSNumber:OSObject{unsigned value=1;unsigned unsigned32BitValue(){return value;}};
struct Controller{OSNumber adapter;bool qualifies=true;unsigned writes=0;std::map<std::string,uint64_t>properties;
 OSObject*getProperty(const char*k){assert(!strcmp(k,"BE201TahoeAdapterVersion"));return qualifies?&adapter:nullptr;}
 void setProperty(const char*k,uint64_t v,unsigned bits){assert(bits==32);++writes;properties[k]=v;}
 void setProperty(const char*k,bool v){++writes;properties[k]=v;}};
struct IC{unsigned ic_state=1;bool ic_wcl_mac_reconfig=false;struct {unsigned if_flags=0x8843;}ic_if;};
struct HAL{Controller c;IC ic;Controller*getController(){return &c;}IC*get80211Controller(){return &ic;}IOReturn setScanHomeAwayTime(unsigned){return 7;}};
struct apple80211_key{};struct apple80211_rsn_ie_data{};struct apple80211ScanRequest{};struct apple80211AssocCandidates{};
namespace AirportWCL{unsigned read32(const uint8_t*p){assert(p);return *p;}}
struct AirportItlwmSkywalkInterface{HAL*fHalService=nullptr;Controller*instance=nullptr;unsigned be201WCLRecorded[4]={};bool scanPending=false,joinPending=false,wclStopping=false,wclBssValid=false;unsigned wclAssociatedBeacons=0;uint8_t wclBeaconInfo[32]={},wclBssInfo[32]={};
 unsigned scanCalls=0,joinCalls=0;IOReturn scanResult=0,joinResult=0;
 void recordBE201WCL(unsigned,IOReturn);static IOReturn wclCommand(OSObject*,void*,void*,void*,void*);
 IOReturn beginWCLScan(apple80211ScanRequest*){++scanCalls;return scanResult;}
 IOReturn beginWCLJoin(apple80211AssocCandidates*){++joinCalls;return joinResult;}
 IOReturn copyWCLChannels(void*){return 7;}IOReturn copyWCLTrafficCounters(void*){return 7;}
 void handleWCLEvent(int,void*){}void clearWCLPMKSA(){}IOReturn installWCLKey(apple80211_key*){return 7;}
 IOReturn accessWCLRSN(apple80211_rsn_ie_data*,bool){return 7;}IOReturn abortWCLJoin(){return 7;}IOReturn leaveWCLNetwork(){return 7;}IOReturn copyWCLExtendedBss(void*){return 7;}void finishWCLScan(IOReturn){}
};
OBSERVER
DISPATCH
int main(){
 HAL h;AirportItlwmSkywalkInterface x;x.fHalService=&h;x.instance=&h.c;
 // Failed admission and invalid kind publish nothing and do not touch counters.
 x.recordBE201WCL(4,-9);h.c.qualifies=false;x.recordBE201WCL(1,-9);h.c.qualifies=true;h.c.adapter.value=2;x.recordBE201WCL(1,-9);h.c.adapter.value=1;assert(h.c.writes==0);
#if TARGET == __MAC_26_0
 for(unsigned kind=0;kind<4;++kind){for(unsigned i=0;i<200;++i)x.recordBE201WCL(kind,-17);unsigned bound=kind==1?32:8;assert(x.be201WCLRecorded[kind]==bound);}
 assert(h.c.properties.at("BE201WCLJoinResult1")==uint32_t(-17));assert(h.c.properties.at("BE201WCLJoinResult32")==uint32_t(-17));assert(!h.c.properties.count("BE201WCLJoinResult33"));
 assert(h.c.writes==6*(8+32+8+8)+64);auto writes=h.c.writes;x.recordBE201WCL(1,0);assert(h.c.writes==writes);assert(h.c.properties.at("BE201WCLJoinResult1")==uint32_t(-17));
#else
 assert(h.c.writes==0);
#endif
 // Actual dispatcher invokes the original operation once and preserves every
 // tested signed status, including busy/error. No join data is inspected.
 for(auto status:{IOReturn(0),IOReturn(-1),IOReturn(-2),IOReturn(0xe00002d5u)}){
  x.scanResult=x.joinResult=status;unsigned scans=x.scanCalls,joins=x.joinCalls;
  assert(x.wclCommand(nullptr,&x,nullptr,nullptr,nullptr)==status);assert(x.scanCalls==scans+1);
  assert(x.wclCommand(nullptr,&x,reinterpret_cast<void*>(1),nullptr,nullptr)==status);assert(x.joinCalls==joins+1);
 }
 x.wclStopping=true;unsigned joins=x.joinCalls;assert(x.wclCommand(nullptr,&x,reinterpret_cast<void*>(1),nullptr,nullptr)==kIOReturnNotReady);assert(x.joinCalls==joins);
 puts("WCL observer admission, bounds, preserved results and original-once dispatch PASS");
}
'''.replace('OBSERVER',observer).replace('DISPATCH',dispatch)
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 for target in [260000,150200]:
  subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',f'-DTARGET={target}',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
  subprocess.run([str(p/'test')],check=True)
