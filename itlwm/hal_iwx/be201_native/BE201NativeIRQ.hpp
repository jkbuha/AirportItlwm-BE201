// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include <IOKit/IOWorkLoop.h>
#include <IOKit/IOInterruptEventSource.h>
#include <IOKit/IOFilterInterruptEventSource.h>
#include <IOKit/pci/IOPCIDevice.h>
class BE201NativeIRQ : public OSObject {
 OSDeclareDefaultStructors(BE201NativeIRQ)
 IOPCIDevice *pci=nullptr;IOMemoryMap *map=nullptr;IOWorkLoop *loop=nullptr;IOInterruptEventSource *source=nullptr;IOSimpleLock *lock=nullptr;
 uint8_t msi=0,msix=0;uint16_t savedMsi=0,savedMsix=0;uint32_t savedTable[4]={};bool tableSaved=false,added=false,active=false;
 struct Sample { uint64_t time; uint32_t hw,fh,gp; }; Sample samples[8]={};unsigned sampleCount=0;
 uint32_t hwSeen=0,fhSeen=0,events=0;bool rxPosted=false;uint64_t postTime=0;
 uint32_t read(unsigned off){auto p=(volatile uint32_t*)map->getVirtualAddress();return OSSwapLittleToHostInt32(p[off/4]);}
 void write(unsigned off,uint32_t v){auto p=(volatile uint32_t*)map->getVirtualAddress();p[off/4]=OSSwapHostToLittleInt32(v);OSSynchronizeIO();}
 void occurred(IOInterruptEventSource*,int){
  IOInterruptState s=IOSimpleLockLockDisableInterrupt(lock);
  if(active){uint32_t hw=read(0x2808),fh=read(0x2800);if(hw!=0xffffffff&&fh!=0xffffffff){
   if(sampleCount<8){auto &v=samples[sampleCount++];clock_get_uptime(&v.time);v.hw=hw;v.fh=fh;v.gp=read(0x24);}
   ++events;hwSeen|=hw;fhSeen|=fh;
   if(hw)write(0x2808,hw);if(fh)write(0x2800,fh);
   if((hw&1)&&!rxPosted){write(0x460,(512U<<16)|8184);clock_get_uptime(&postTime);rxPosted=true;}
   write(0x2810,1); // vector0 IAR acknowledgement after servicing causes
  }}IOSimpleLockUnlockEnableInterrupt(lock,s);
 }
 static bool primary(OSObject *owner,IOFilterInterruptEventSource*){
  // Fixed MMIO/lock/timestamp operations only: no allocation, sleep, or logging.
  static_cast<BE201NativeIRQ*>(owner)->occurred(nullptr,0);return false;
 }
 static void secondary(OSObject*,IOInterruptEventSource*,int){}
 static IOReturn disableAction(OSObject *object,void*,void*,void*,void*){
  auto me=static_cast<BE201NativeIRQ*>(object);if(me->source)me->source->disable();return kIOReturnSuccess;
 }
public:
 bool setup(IOPCIDevice *device){
  if(!OSObject::init())return false;pci=device;pci->retain();map=pci->mapDeviceMemoryWithIndex(0);
  lock=IOSimpleLockAlloc();if(!map||map->getLength()<0x3008||!lock)return false;
  uint8_t cap=pci->configRead8(0x34)&0xfc;bool seen[256]={};for(unsigned n=0;cap>=0x40&&n<48;++n){if(seen[cap])break;seen[cap]=true;
   uint8_t id=pci->configRead8(cap);if(id==5)msi=cap;if(id==0x11)msix=cap;cap=pci->configRead8(cap+1)&0xfc;}
  if(!msi||!msix)return false;int type=0;if(pci->getInterruptType(1,&type)!=kIOReturnSuccess||!(type&kIOInterruptTypePCIMessaged))return false;
  savedMsi=pci->configRead16(msi+2);savedMsix=pci->configRead16(msix+2);
  uint32_t a0=pci->configRead32(msi+4),a1=(savedMsi&0x80)?pci->configRead32(msi+8):0;
  uint16_t data=pci->configRead16(msi+((savedMsi&0x80)?12:8));if(!a0&&!a1)return false;
  if(pci->configRead32(msix+4)!=0x2000)return false;
  for(unsigned i=0;i<4;++i)savedTable[i]=read(0x2000+i*4);tableSaved=true;
  loop=IOWorkLoop::workLoop();if(!loop)return false;
  source=IOFilterInterruptEventSource::filterInterruptEventSource(this,secondary,primary,pci,1);
  if(!source||loop->addEventSource(source)!=kIOReturnSuccess)return false;added=true;
  pci->configWrite16(msix+2,(savedMsix|0x4000)&~0x8000U); // never enable MSI and MSI-X simultaneously
  source->enable(); // register the platform vector; keep PCI MSI disabled while using MSI-X
  a0=pci->configRead32(msi+4);a1=(savedMsi&0x80)?pci->configRead32(msi+8):0;
  data=pci->configRead16(msi+((savedMsi&0x80)?12:8));if(!a0&&!a1)return false;
  pci->configWrite16(msi+2,savedMsi&~1U);pci->configWrite16(msix+2,savedMsix|0xc000);
  write(0x200c,1);write(0x2000,a0);write(0x2004,a1);write(0x2008,data);
  return read(0x2000)==a0&&read(0x2004)==a1&&read(0x2008)==data&&(read(0x200c)&1);
 }
 bool arm(){
  if(!source||!tableSaved)return false;IOInterruptState s=IOSimpleLockLockDisableInterrupt(lock);active=true;IOSimpleLockUnlockEnableInterrupt(lock,s);
  write(0x200c,0);pci->configWrite16(msix+2,(savedMsix|0x8000)&~0x4000U);
  return (pci->configRead16(msix+2)&0xc000)==0x8000&&!(read(0x200c)&1);
 }
 uint32_t causes(){IOInterruptState s=IOSimpleLockLockDisableInterrupt(lock);uint32_t v=hwSeen;IOSimpleLockUnlockEnableInterrupt(lock,s);return v;}
 bool posted(uint64_t &time){IOInterruptState s=IOSimpleLockLockDisableInterrupt(lock);bool v=rxPosted;time=postTime;IOSimpleLockUnlockEnableInterrupt(lock,s);return v;}
 void dump(uint64_t start){
  Sample copy[8];unsigned count;IOInterruptState s=IOSimpleLockLockDisableInterrupt(lock);
  count=sampleCount;memcpy(copy,samples,sizeof(copy));IOSimpleLockUnlockEnableInterrupt(lock,s);
  for(unsigned n=0;n<count;++n){uint64_t ns=0;if(copy[n].time>=start)absolutetime_to_nanoseconds(copy[n].time-start,&ns);
   BE201Log::append("BE201-LAB stage3 primary IRQ sample=%u elapsed_us=%llu HW=0x%x FH=0x%x GP=0x%x\n",n,ns/1000,copy[n].hw,copy[n].fh,copy[n].gp);}
 }
 unsigned eventCount(){IOInterruptState s=IOSimpleLockLockDisableInterrupt(lock);unsigned v=events;IOSimpleLockUnlockEnableInterrupt(lock,s);return v;}
 void close(){
  if(lock){IOInterruptState s=IOSimpleLockLockDisableInterrupt(lock);active=false;IOSimpleLockUnlockEnableInterrupt(lock,s);}
  if(pci&&msix&&tableSaved){pci->configWrite16(msix+2,pci->configRead16(msix+2)|0x4000);write(0x200c,1);}
  if(loop&&source&&added){loop->runAction(disableAction,this);loop->removeEventSource(source);added=false;}
  if(source){source->release();source=nullptr;}
  if(pci&&tableSaved){for(unsigned i=0;i<4;++i)write(0x2000+i*4,savedTable[i]);pci->configWrite16(msix+2,savedMsix);pci->configWrite16(msi+2,savedMsi);tableSaved=false;}
  if(loop){loop->release();loop=nullptr;}if(map){map->release();map=nullptr;}if(pci){pci->release();pci=nullptr;}if(lock){IOSimpleLockFree(lock);lock=nullptr;}
 }
 void free() override{close();OSObject::free();}
};
OSDefineMetaClassAndStructors(BE201NativeIRQ,OSObject)
