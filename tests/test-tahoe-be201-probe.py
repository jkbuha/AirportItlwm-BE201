"""Actual Tahoe probe methods: physical matching, native IRQ ownership and options."""
from pathlib import Path
import subprocess,tempfile,plistlib
r=Path(__file__).resolve().parents[1]
s=(r/'AirportItlwm/IOPCIEDeviceWrapper.cpp').read_text();a=s.index('IOService* IOPCIEDeviceWrapper::\nprobe(');probe=s[a:s.index('\nbool IOPCIEDeviceWrapper::\nstart(',a)]
s=(r/'AirportItlwm/AirportItlwmV2.cpp').read_text();a=s.index('IOService* AirportItlwm::probe(');controller=s[a:s.index('\n#define LOWER32',a)]
s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text();a=s.index('bool ItlBE201::match(');match=s[a:s.index('\nbool ItlBE201::attach(',a)]
profile=plistlib.loads((r/'AirportItlwm/WCL/Info.plist').read_bytes())['IOKitPersonalities']['itlwm-BE201']
assert profile['IOPCIMatch']=='0xa8408086' and profile['IOPCISecondaryMatch']=='0x40e08086'
assert profile['IOClass']=='IOPCIEDeviceWrapper' and profile['BE201VHT80Enabled'] is False
code=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#define XYLog(...) ((void)0)
#define AIRPORT_WCL 1
#define __MAC_26_0 260000
#define __IO80211_TARGET 260000
#define OSDynamicCast(T,p) dynamic_cast<T*>(p)
using UInt8=uint8_t;using SInt32=int32_t;
constexpr unsigned kIOPCIConfigVendorID=0,kIOPCIConfigDeviceID=2,kIOPCIConfigSubSystemVendorID=0x2c,kIOPCIConfigSubSystemID=0x2e;
constexpr unsigned PCI_CAP_ID_MSIX=0x11,PCI_CAP_ID_MSI=5,PCI_MSIX_FLAGS_ENABLE=0x8000;
struct OSObject {virtual ~OSObject()=default;};OSObject trueValue,falseValue,otherValue;OSObject*const kOSBooleanTrue=&trueValue;
struct IOService:OSObject {virtual IOService*probe(IOService*p,SInt32*){return p;}};
unsigned irqWrites=0,allocations=0;bool failAllocation=false;
struct IOPCIDevice:IOService {unsigned vendor=0x8086,id=0xa840,subvendor=0x8086,subid=0x40e0;
 unsigned configRead16(unsigned offset){switch(offset){case 0:return vendor;case 2:return id;case 0x2c:return subvendor;case 0x2e:return subid;default:assert(false);return 0;}}
 void findPCICapability(unsigned which,UInt8*out){assert(which==PCI_CAP_ID_MSIX||which==PCI_CAP_ID_MSI);*out=1;}};
struct ItlHalService:OSObject {virtual unsigned kind()const=0;void release(){delete this;}};
struct ItlBE201:ItlHalService{static bool match(IOPCIDevice*);unsigned kind()const override{return 201;}
 static void*operator new(size_t n)noexcept{++allocations;return failAllocation?nullptr:::operator new(n);}
 static void operator delete(void*p){::operator delete(p);}};
struct ItlIwx:ItlHalService{static bool iwx_match(IOPCIDevice*p){return p->id==0x2723;}unsigned kind()const override{return 1;}};
struct ItlIwm:ItlHalService{static bool iwm_match(IOPCIDevice*p){return p->id==0x24fd;}unsigned kind()const override{return 2;}};
struct ItlIwn:ItlHalService{static bool iwn_match(IOPCIDevice*p){return p->id==0x4230;}unsigned kind()const override{return 3;}};
struct IOPCIEDeviceWrapper:IOService {ItlHalService*fHalService=nullptr;IOPCIDevice*pciNub=nullptr;OSObject*option=nullptr;
 IOService*probe(IOService*,SInt32*)override;OSObject*getProperty(const char*n){assert(!strcmp(n,"BE201VHT80Enabled"));return option;}};
void pciMsiXClearAndSet(IOPCIDevice*,unsigned,unsigned,unsigned){++irqWrites;}
void pciMsiSetEnable(IOPCIDevice*,unsigned,unsigned){++irqWrites;}
MATCH
#define super IOService
PROBE
struct AirportItlwm:IOService {ItlHalService*fHalService=nullptr;IOPCIDevice*pciNub=nullptr;bool vht=false;unsigned version=0;
 IOService*probe(IOService*,SInt32*)override;
 void setProperty(const char*n,bool b){assert(!strcmp(n,"BE201VHT80Enabled"));vht=b;}
 void setProperty(const char*n,unsigned v,unsigned bits){assert(!strcmp(n,"BE201TahoeAdapterVersion")&&bits==32);version=v;}};
CONTROLLER
int main(){unsigned cases=0;
 for(unsigned scenario=0;scenario<10;++scenario){IOPCIDevice pci;IOPCIEDeviceWrapper wrapper;irqWrites=allocations=0;failAllocation=false;
  switch(scenario){case 1:pci.vendor++;break;case 2:pci.id++;break;case 3:pci.subvendor++;break;case 4:pci.subid++;break;case 5:failAllocation=true;break;case 6:pci.id=0x2723;break;case 7:pci.id=0x24fd;break;case 8:pci.id=0x4230;break;}
  auto result=wrapper.probe(scenario==9?nullptr:&pci,nullptr);bool be=scenario==0,legacy=scenario>=6&&scenario<=8;
  assert(bool(result)==(be||legacy));assert(irqWrites==(legacy?2:0));assert(allocations==unsigned(be||scenario==5));
  if(result){assert(wrapper.pciNub==&pci);assert(wrapper.fHalService->kind()==(be?201:scenario-5));delete wrapper.fHalService;}++cases;
 }
 for(OSObject*option:{(OSObject*)nullptr,&trueValue,&falseValue,&otherValue}){IOPCIDevice pci;IOPCIEDeviceWrapper wrapper;ItlBE201 hal;wrapper.pciNub=&pci;wrapper.fHalService=&hal;wrapper.option=option;AirportItlwm controller;
  assert(controller.probe(&wrapper,nullptr)==&wrapper);assert(controller.version==1&&controller.vht==(option==&trueValue));++cases;
 }
 {AirportItlwm c;assert(!c.probe(nullptr,nullptr));IOPCIEDeviceWrapper w;assert(!c.probe(&w,nullptr));cases+=2;}
 puts("PASS 16 actual Tahoe probe cases: exact BE201 identity, no legacy IRQ writes, allocation failure, legacy devices and typed VHT option");}
'''.replace('MATCH',match).replace('PROBE',probe).replace('CONTROLLER',controller)
code=code.replace('nullptr:::operator','nullptr : ::operator').replace('#include <new>','#include <new>\n#include <initializer_list>')
with tempfile.TemporaryDirectory()as t:
 p=Path(t);(p/'test.cpp').write_text(code);subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True);subprocess.run([str(p/'test')],check=True)
