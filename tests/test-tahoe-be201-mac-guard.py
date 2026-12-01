"""Actual MAC setter/bootstrap admission, reentrancy and failure propagation."""
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'AirportItlwm/AirportItlwmV2.cpp').read_text()
a=s.index('IOReturn AirportItlwm::applyBE201HardwareAddress(');helper=s[a:s.index('\n#endif',a)]
a=s.index('IOReturn AirportItlwm::setHardwareAddress(');method=s[a:s.index('\nUInt32 AirportItlwm::getFeatures()',a)]
s=(r/'AirportItlwm/WCL/WCL.hpp').read_text();a=s.index('enum class MacUpdate');plan=s[a:s.index('// Returns true',a)]
ether=(r/'itl80211/openbsd/sys/_if_ether.h').read_text()
a=ether.index('static inline int\nif_setlladdr(');actual_ifset=ether[a:ether.index('\nstatic inline int\nif_attach(',a)].replace('if_setlladdr(', 'actual_if_setlladdr(',1)
code=r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <functional>
#define AIRPORT_WCL 1
#define __MAC_26_0 260000
#define __IO80211_TARGET TARGET
#define OSDynamicCast(T,p) dynamic_cast<T*>(p)
using UInt8=uint8_t;using UInt32=uint32_t;using IOReturn=int32_t;using errno_t=int;
constexpr IOReturn kIOReturnSuccess=0,kIOReturnBadArgument=-1,kIOReturnBusy=-2,kIOReturnNotReady=-3,kIOReturnError=-4,kIOReturnUnsupported=-5;
constexpr unsigned IFF_UP=1,IFF_RUNNING=0x40,IEEE80211_S_INIT=0;
constexpr int IEEE80211_EVT_DRIVER_STOPPED=1,IEEE80211_EVT_DRIVER_READY=2;
const char*kIOMACAddress="IOMACAddress";struct OSObject{};
namespace AirportWCL{PLAN}
struct IOEthernetAddress{uint8_t bytes[6];};
struct _ifnet{unsigned if_flags=IFF_UP|IFF_RUNNING;};
struct arpcom{_ifnet ac_if;uint8_t ac_enaddr[6]={0x10,2,3,4,5,6};};
constexpr unsigned ETHER_ADDR_LEN=6;
struct IC{arpcom ic_ac;uint8_t ic_myaddr[6]={0x10,2,3,4,5,6};unsigned ic_state=1;bool ic_wcl_mac_reconfig=false;unsigned stopped=0,ready=0;void(*ic_event_handler)(IC*,int,void*)=event;
 static void event(IC*p,int code,void*){if(code==1)++p->stopped;else{++p->ready;p->ic_wcl_mac_reconfig=false;}}
};
#define ic_if ic_ac.ac_if
struct Gate{std::function<void()> hook;
 IOReturn runAction(IOReturn(*f)(OSObject*,void*,void*,void*,void*),void*p){if(hook){auto h=hook;hook=nullptr;h();}return f(nullptr,p,nullptr,nullptr,nullptr);}};
Gate*_fCommandGate=nullptr;
struct HAL{virtual ~HAL()=default;bool native=false;IC ic;Gate gate;unsigned disables=0,enables=0;int stopStatus=0,startStatus=0;uint8_t bootMac[6]{};std::function<void()> enableHook;
 IC*get80211Controller(){return &ic;}Gate*getMainCommandGate(){return &gate;}
 IOReturn disable(void*){++disables;if(stopStatus)return stopStatus;ic.ic_if.if_flags=0;
#if TARGET == __MAC_26_0
 if(native && ic.ic_wcl_mac_reconfig){ic.ic_wcl_mac_reconfig=false;if(ic.ic_event_handler)ic.ic_event_handler(&ic,1,nullptr);}
#endif
 return 0;}
 IOReturn enable(void*){++enables;
#if TARGET == __MAC_26_0
 memcpy(bootMac,native?ic.ic_myaddr:ic.ic_ac.ac_enaddr,6);
#else
 memcpy(bootMac,ic.ic_ac.ac_enaddr,6);
#endif
if(enableHook){auto h=enableHook;enableHook=nullptr;h();}if(!startStatus)ic.ic_if.if_flags=IFF_UP|IFF_RUNNING;return startStatus;}
};
struct ItlBE201:HAL{ItlBE201(){native=true;}};
struct BSD{bool ready=true;unsigned writes=0;void*getIfnet(){return ready?this:nullptr;}void setProperty(const char*,UInt8*,UInt32){++writes;}};
unsigned bsdCalls=0,nativeCalls=0;int bsdError=0;
errno_t ifnet_set_lladdr(void*p,const void*,UInt32 n){assert(p&&n==6);++bsdCalls;return bsdError;}
ACTUAL_IFSET
int if_setlladdr(_ifnet*p,const UInt8*a){++nativeCalls;return actual_if_setlladdr(p,a);}
struct AirportItlwm{void*fNetIf=reinterpret_cast<void*>(1);HAL*fHalService=nullptr;BSD*bsdInterface=nullptr;bool be201MacUpdateInProgress=false;unsigned version=0;
 IOReturn setHardwareAddress(const void*,UInt32);IOReturn applyBE201HardwareAddress(const UInt8*);
 void setProperty(const char*k,unsigned v,unsigned bits){assert(!strcmp(k,"BE201WCLMacBootstrapVersion")&&bits==32);version=v;}};
#if TARGET == __MAC_26_0
HELPER
#endif
METHOD
struct Fixture{ItlBE201 hal;BSD bsd;AirportItlwm c;Fixture(){c.fHalService=&hal;c.bsdInterface=&bsd;_fCommandGate=&hal.gate;bsdCalls=nativeCalls=0;bsdError=0;}};
int main(){
 const uint8_t desired[6]={0x12,9,8,7,6,5},factory[6]={0x10,2,3,4,5,6},group[6]={1,2,3,4,5,6},zero[6]={};
 {Fixture f;actual_if_setlladdr(&f.hal.ic.ic_ac.ac_if,desired);assert(!memcmp(f.hal.ic.ic_ac.ac_enaddr,desired,6));assert(!memcmp(f.hal.ic.ic_myaddr,factory,6));}
 {Fixture f;assert(f.c.setHardwareAddress(nullptr,6)==kIOReturnError);assert(f.c.setHardwareAddress(desired,5)==kIOReturnBadArgument);assert(f.c.setHardwareAddress(group,6)==kIOReturnBadArgument);assert(f.c.setHardwareAddress(zero,6)==kIOReturnBadArgument);assert(!bsdCalls&&!nativeCalls&&!f.hal.disables);}
 {Fixture f;assert(f.c.setHardwareAddress(factory,6)==0);assert(bsdCalls==1&&f.bsd.writes==1&&!f.hal.disables&&!f.hal.enables);
#if TARGET == __MAC_26_0
 assert(nativeCalls==1);
#else
 assert(!nativeCalls);
#endif
}
 {Fixture f;f.hal.ic.ic_if.if_flags=IFF_UP;assert(f.c.setHardwareAddress(desired,6)==kIOReturnBusy);assert(!bsdCalls);}
 {Fixture f;f.bsd.ready=false;assert(f.c.setHardwareAddress(factory,6)==kIOReturnNotReady);assert(!bsdCalls);}
 {Fixture f;assert(f.c.setHardwareAddress(desired,6)==0);assert(f.hal.disables==1&&f.hal.enables==1&&nativeCalls==1&&bsdCalls==1);assert(!memcmp(f.hal.bootMac,desired,6));assert(!memcmp(f.hal.ic.ic_ac.ac_enaddr,desired,6));assert(f.hal.ic.ic_wcl_mac_reconfig);assert(!f.c.be201MacUpdateInProgress);
#if TARGET == __MAC_26_0
 assert(f.hal.ic.stopped==1&&!f.hal.ic.ready&&f.c.version==2);assert(f.c.setHardwareAddress(factory,6)==kIOReturnBusy);
#endif
 }
#if TARGET == __MAC_26_0
 {Fixture f;memcpy(f.hal.ic.ic_myaddr,desired,6);assert(memcmp(f.hal.ic.ic_ac.ac_enaddr,desired,6));assert(f.c.setHardwareAddress(desired,6)==0);assert(!memcmp(f.hal.ic.ic_ac.ac_enaddr,desired,6)&&!memcmp(f.hal.ic.ic_myaddr,desired,6));assert(!f.hal.disables&&!f.hal.enables&&f.c.version==2);}
 {Fixture f;f.hal.ic.ic_if.if_flags=0;assert(f.c.setHardwareAddress(desired,6)==kIOReturnNotReady);assert(!bsdCalls&&!f.hal.disables);}
 {Fixture f;f.hal.ic.ic_event_handler=nullptr;assert(f.c.setHardwareAddress(desired,6)==kIOReturnNotReady);assert(!f.hal.disables);}
 {Fixture f;f.hal.stopStatus=-66;assert(f.c.setHardwareAddress(desired,6)==-66);assert(!bsdCalls&&!nativeCalls&&!f.hal.enables&&!f.c.be201MacUpdateInProgress);assert(!memcmp(f.hal.ic.ic_myaddr,factory,6));}
 {Fixture f;bsdError=1;assert(f.c.setHardwareAddress(desired,6)==kIOReturnError);assert(f.hal.enables==1&&f.hal.disables==1&&!nativeCalls);assert(!memcmp(f.hal.bootMac,factory,6));assert(!f.c.be201MacUpdateInProgress);}
 {Fixture f;f.hal.startStatus=-77;assert(f.c.setHardwareAddress(desired,6)==-77);assert(f.hal.enables==1&&f.hal.disables==2&&!f.hal.ic.ic_wcl_mac_reconfig&&!f.c.be201MacUpdateInProgress&&!f.hal.ic.ready);}
 {Fixture f;unsigned nested=0;f.hal.enableHook=[&]{assert(f.c.be201MacUpdateInProgress);assert(f.c.setHardwareAddress(factory,6)==kIOReturnBusy);assert(f.c.setHardwareAddress(desired,6)==0);assert(f.c.be201MacUpdateInProgress);++nested;};assert(f.c.setHardwareAddress(desired,6)==0);assert(nested==1&&f.hal.enables==1&&!f.c.be201MacUpdateInProgress);}
 {Fixture f;uint8_t caller[6];memcpy(caller,desired,6);f.hal.gate.hook=[&]{memset(caller,0,6);};assert(f.c.setHardwareAddress(caller,6)==0);assert(!memcmp(f.hal.bootMac,desired,6));}
#endif
 {HAL legacy;BSD bsd;AirportItlwm c;c.fHalService=&legacy;c.bsdInterface=&bsd;assert(c.setHardwareAddress(desired,6)==0);assert(legacy.disables==1&&legacy.enables==1&&legacy.ic.ic_wcl_mac_reconfig);assert(!c.version);}
 puts("PASS actual MAC methods: bootstrap address, no false READY, failure propagation, immutable gated request, reentrant replay, legacy scope");
}
'''.replace('PLAN',plan).replace('HELPER',helper).replace('METHOD',method).replace('ACTUAL_IFSET',actual_ifset)
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 for target in [260000,150200]:
  subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',f'-DTARGET={target}',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
  subprocess.run([str(p/'test')],check=True)

 # Mutation control: removing the independent native-address write must fail
 # even though the actual if_setlladdr helper still updates ac_enaddr.
 mutated=code.replace('memcpy(ic->ic_myaddr, address, 6);','/* mutation: omitted native address update */')
 assert mutated!=code
 (p/'mutated.cpp').write_text(mutated)
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined','-DTARGET=260000',str(p/'mutated.cpp'),'-o',str(p/'mutated')],check=True)
 result=subprocess.run([str(p/'mutated')],capture_output=True)
 assert result.returncode!=0, 'Fixture failed to detect native/Ethernet address divergence'
 print('PASS mutation control: omitted ic_myaddr synchronization is detected with actual if_setlladdr implementation')
