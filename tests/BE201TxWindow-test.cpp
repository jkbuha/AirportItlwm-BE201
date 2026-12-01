#include "itlwm/hal_iwx/be201_native/be201_rings.hpp"
#include <cassert>
#include <initializer_list>
#include <cstdio>
int main(){
 for(unsigned window: {1U,4U,32U}){
  be201::TxWindow q;unsigned logical,slot;
  for(unsigned round=0;round<100000;++round){
   while(q.pending<window){assert(q.begin(logical,slot));assert(slot==(logical&127));}
   unsigned before=q.completed,pending=q.pending;
   assert(q.finish(before)==0&&q.pending==pending);
   assert(q.finish((before+pending+1)&65535)==0&&q.pending==pending);
   unsigned n=1+(round%pending);assert(q.finish((before+n)&65535)==n);
   assert(q.pending<=32&&q.submitted-q.reclaimed==q.pending);
  }
 }
 puts("PASS real TxWindow: 1/4/32 queue depths, cumulative/partial/stale/future SSNs and repeated16-bit wrap");
}
