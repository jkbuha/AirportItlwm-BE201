#include "itlwm/hal_iwx/BE201RxAudit.hpp"
#include <cassert>
#include <cstring>
#include <cstdio>
int main(){
 unsigned char rx[256]{},saved[256];BE201RxAudit a{};
 assert(!BE201RxAudit::inspect(nullptr,256,a));
 rx[0]=54;rx[12]=0x43;rx[13]=2;rx[64]=0x88;rx[65]=0x42;rx[3]=0x20;
 // Candidate A: IV immediately after MAC header, then padding (Linux contract).
 rx[90]=1;rx[93]=0x20;
 assert(BE201RxAudit::inspect(rx,118,a)&&a.alternateIV&&!a.currentIV&&a.qos&&a.padded);
 // Candidate B: padding before IV (working stage64 byte interpretation).
 memset(rx+90,0,20);rx[92]=1;rx[95]=0x20;
 assert(BE201RxAudit::inspect(rx,118,a)&&!a.alternateIV&&a.currentIV);
 rx[68]=1;rx[3]|=0x40;rx[4]=0x82;
 assert(BE201RxAudit::inspect(rx,118,a)&&a.group&&a.amsdu&&a.subframe==0x82);
 memcpy(saved,rx,sizeof(rx));
 for(unsigned n=0;n<65536;++n){
  rx[0]=n;rx[1]=n>>8;
  for(unsigned size=0;size<=sizeof(rx);++size){
   BE201RxAudit b{};bool ok=BE201RxAudit::inspect(rx,size,b);
   if(ok){assert(b.sampleBytes<=12);BE201RxView v{};assert(BE201RxView::parse(rx,size,v)&&v.hardwareCcmp);}
  }
  assert(!memcmp(rx+2,saved+2,sizeof(rx)-2));
 }
 puts("PASS: both IV layouts, QoS/group/AMSDU, all descriptor lengths and truncations, no input mutation");
}
