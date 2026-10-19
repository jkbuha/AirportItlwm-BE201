#include "itlwm/hal_iwx/BE201RxBA.hpp"
#include <cassert>
#include <cstdio>
int main(){BE201RxBA c{};
 for(unsigned tid=0;tid<16;++tid){
  assert(c.add(tid,4095,64));assert(BE201RxBA::le32(c.bytes)==0&&BE201RxBA::le32(c.bytes+4)==2&&c.bytes[8]==tid&&BE201RxBA::le16(c.bytes+12)==4095&&BE201RxBA::le16(c.bytes+14)==64);
  assert(c.remove(tid)&&BE201RxBA::le32(c.bytes)==2&&BE201RxBA::le32(c.bytes+4)==2&&BE201RxBA::le32(c.bytes+8)==tid);
 }
 assert(!c.add(16,0,64)&&!c.add(0,4096,64)&&!c.add(0,0,0)&&!c.add(0,0,65)&&!c.remove(16));
 unsigned id;unsigned char reply[4]={31,0,0,0};assert(BE201RxBA::reply(reply,4,id)&&id==31);
 reply[0]=32;assert(!BE201RxBA::reply(reply,4,id));reply[0]=0;assert(!BE201RxBA::reply(reply,3,id)&&!BE201RxBA::reply(nullptr,4,id));
 for(unsigned a=0;a<4096;++a){assert(!BE201RxBA::forward(a,a));assert(BE201RxBA::forward(a,(a+1)&4095));assert(!BE201RxBA::forward(a,(a-1)&4095));assert(!BE201RxBA::forward(a,(a+2048)&4095));}
 unsigned char release[8]={2,0,0xff,0xf};BE201RxBA::Release r{};
 for(unsigned n=0;n<4;++n)assert(!BE201RxBA::release(0xc3,release,n,r));
 assert(BE201RxBA::release(0xc3,release,4,r)&&r.id==2&&r.nssn==4095&&r.tid==16);
 release[3]=0x10;assert(!BE201RxBA::release(0xc3,release,4,r));
 unsigned char bar[8]={0x13,0,0,0,0x23,1,0,2};
 assert(BE201RxBA::release(0xc2,bar,8,r)&&r.id==2&&r.tid==3&&r.station==1&&r.nssn==0x123);
 bar[0]=0x23;assert(!BE201RxBA::release(0xc2,bar,8,r));
 puts("PASS RXBA v2 command layout, TID/window/response bounds, sequence wrap, FRAME/BAR releases");
}
