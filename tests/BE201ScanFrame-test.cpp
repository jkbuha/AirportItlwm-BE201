#include "itlwm/hal_iwx/BE201ScanFrame.hpp"
#include <cassert>
#include <cstdio>
int main(){
 unsigned char frame[24]{},peer[6]={2,1,2,3,4,5};memcpy(frame+16,peer,6);
 for(unsigned fc=0;fc<256;++fc){
  frame[0]=fc;assert(!be201ForeignScanFrame(frame,sizeof frame,peer));
  frame[16]^=2;
  assert(be201ForeignScanFrame(frame,sizeof frame,peer)==(fc==0x80||fc==0x50));
  frame[16]^=2;
 }
 assert(!be201ForeignScanFrame(nullptr,24,peer));assert(!be201ForeignScanFrame(frame,23,peer));
 memcpy(frame+10,peer,6);memcpy(frame+16,peer,6);
 for(unsigned fc=0;fc<256;++fc){
  frame[0]=fc;assert(!be201ForeignLinkFrame(frame,24,peer));
  frame[10]^=2;
  assert(be201ForeignLinkFrame(frame,24,peer)==(!(fc&3)&&((fc&12)==0||(fc&12)==8)));
  frame[10]^=2;frame[16]^=2;
  assert(be201ForeignLinkFrame(frame,24,peer)==(!(fc&3)&&(fc&12)==0));frame[16]^=2;
 }
 assert(!be201ForeignLinkFrame(nullptr,24,peer));assert(!be201ForeignLinkFrame(frame,23,peer));
 puts("Foreign scan frames isolated; current peer and all non-scan frame types preserve link bookkeeping");
}
