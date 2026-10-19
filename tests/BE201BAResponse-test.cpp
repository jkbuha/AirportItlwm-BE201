#include "itlwm/hal_iwx/BE201BAResponse.hpp"
#include <cassert>
#include <cstring>
#include <cstdio>
void put(unsigned char*p,unsigned n){p[0]=n;p[1]=n>>8;}
int main(){unsigned char p[64]{};BE201BAResponse ba{};
 assert(!BE201BAResponse::parse(nullptr,64,ba));
 p[4]=1;p[7]=2;p[24]=0x34;p[25]=0x12;put(p+28,1);put(p+30,1);put(p+32,3);put(p+34,4);
 for(unsigned n=0;n<44;++n)assert(!BE201BAResponse::parse(p,n,ba));
 assert(BE201BAResponse::parse(p,44,ba)&&ba.rate==0x1234&&ba.retries==2&&ba.count==1);
 be201::TxWindow q;unsigned logical,slot;for(unsigned i=0;i<8;++i)assert(q.begin(logical,slot));
 assert(ba.reclaim(2,q)==0&&q.pending==8);assert(ba.reclaim(3,q)==4&&q.pending==4);
 assert(ba.reclaim(3,q)==0&&q.pending==4); // duplicate
 put(p+34,9);assert(ba.reclaim(3,q)==0&&q.pending==4); // future index
 p[4]=2;assert(BE201BAResponse::parse(p,44,ba)&&ba.reclaim(3,q)==0);p[4]=1;
 put(p+34,8);assert(BE201BAResponse::parse(p,44,ba)&&ba.reclaim(3,q)==4&&q.pending==0);
 q.next=q.completed=65534;q.submitted=q.reclaimed=0;
 for(unsigned i=0;i<4;++i)assert(q.begin(logical,slot));put(p+34,1);
 assert(BE201BAResponse::parse(p,44,ba)&&ba.reclaim(3,q)==3&&q.pending==1);
 assert(q.finish(2)==1&&q.pending==0); // mixed single and compressed completion
 for(unsigned n=0;n<65536;++n){put(p+28,n);for(unsigned size=0;size<=64;++size){BE201BAResponse b{};
  if(BE201BAResponse::parse(p,size,b)){assert(size>=32+b.count*8+4);assert(b.entries+b.count*8<=p+size);}
 }}
 puts("PASS compressed BA: Linux44-byte TFD+RATID layout, all lengths/counts, wrong queues/stations, stale/future SSNs, wrap, mixed completion");
}
