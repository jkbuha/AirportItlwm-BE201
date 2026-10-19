// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include <IOKit/IOLib.h>
#include <kern/clock.h>
#include <stdarg.h>
class BE201Log {
public:
 static constexpr unsigned capacity=65536;
 static char bytes[capacity];static unsigned head,count;static IOSimpleLock *lock;
 static bool init(){if(!lock)lock=IOSimpleLockAlloc();return lock;}
 static void shutdown(){if(lock){IOSimpleLockFree(lock);lock=nullptr;}head=count=0;}
 static void reset(){if(!lock)return;IOInterruptState s=IOSimpleLockLockDisableInterrupt(lock);head=count=0;IOSimpleLockUnlockEnableInterrupt(lock,s);}
 static void append(const char *format,...){
  if(!lock)return;char line[512];uint64_t t,n;clock_get_uptime(&t);absolutetime_to_nanoseconds(t,&n);
  int p=snprintf(line,sizeof(line),"[%llu us] ",n/1000ULL);if(p<0||unsigned(p)>=sizeof(line))return;
  va_list ap;va_start(ap,format);int k=vsnprintf(line+unsigned(p),sizeof(line)-unsigned(p),format,ap);va_end(ap);
  if(k<0)return;unsigned len=(unsigned)(p+k);if(len>=sizeof(line))len=sizeof(line)-1;
  IOInterruptState s=IOSimpleLockLockDisableInterrupt(lock);
  for(unsigned i=0;i<len;++i){bytes[head]=line[i];head=(head+1)%capacity;if(count<capacity)++count;}
  IOSimpleLockUnlockEnableInterrupt(lock,s);
 }
 static unsigned copy(char *out,unsigned limit){
  if(!lock||!limit)return 0;IOInterruptState s=IOSimpleLockLockDisableInterrupt(lock);
  unsigned n=count<limit-1?count:limit-1,begin=(head+capacity-count)%capacity;
  for(unsigned i=0;i<n;++i)out[i]=bytes[(begin+i)%capacity];out[n]=0;
  IOSimpleLockUnlockEnableInterrupt(lock,s);return n;
 }
};
char BE201Log::bytes[BE201Log::capacity]={};unsigned BE201Log::head=0,BE201Log::count=0;IOSimpleLock *BE201Log::lock=nullptr;
