#include <cassert>
#include <cstdio>
#include <vector>
#include "itlwm/hal_iwx/BE201ScanEbs.hpp"
using namespace be201_airport;
void word(std::vector<uint8_t>&b,unsigned x){for(unsigned i=0;i<4;++i)b.push_back(uint8_t(x>>(8*i)));}
int main(){
 std::vector<uint8_t>b(88);word(b,18);word(b,4);word(b,1U<<25);
 word(b,29);word(b,8);word(b,1);word(b,1U<<12);
 auto read=[&](){return scanEbsCaps({b.data(),b.size()});};
 auto caps=read();assert(caps.supported&&caps.fragmented);
 for(size_t n=0;n<88;++n)assert(!scanEbsCaps({b.data(),n}).supported);
 assert(!scanEbsCaps({nullptr,100}).supported);
 b[99]=0;caps=read();assert(!caps.supported&&!caps.fragmented);b[99]=2;
 b[113]=0;caps=read();assert(caps.supported&&!caps.fragmented);b[113]=0x10;
 b.push_back(1);assert(!read().supported);b.pop_back(); // truncated trailing TLV
 b[104]=255;assert(!read().supported);b[104]=8; // invalid API length
 ScanEbsPolicy p;p.reset({true,true});assert(!p.use(true,false,false));
 ScanCompletion c{};c.status=1;c.ebs=3;p.complete(true,c,false);
 assert(p.use(true,false,false)&&p.use(true,false,true));
 assert(!p.use(false,false,false)&&!p.use(true,true,false));
 c.ebs=0;p.complete(true,c,true);assert(!p.failed&&p.use(true,false,true));
 c.ebs=3;p.complete(true,c,true);assert(!p.failed);
 for(unsigned failure:{1U,2U}){
  p.reset({true,true});p.complete(true,c,false);c.ebs=failure;p.complete(true,c,true);
  assert(p.failed&&!p.use(true,false,false));c.ebs=0;p.complete(true,c,true);assert(p.failed);
  c.ebs=3;
 }
 p.reset({true,false});p.complete(true,c,false);assert(p.use(true,false,false)&&!p.use(true,false,true));
 c.status=2;p.complete(true,c,true);assert(p.failed); // aborted optimized scan
 p.reset({true,true});p.complete(false,c,false);assert(p.failed&&!p.warm);
 uint8_t data[16]{};data[6]=1;data[7]=3;
 assert(ScanCompletion::parse(data,16,c)&&c.status==1&&c.ebs==3);
 for(unsigned n=0;n<16;++n)assert(!ScanCompletion::parse(data,n,c));
 data[0]=1;assert(!ScanCompletion::parse(data,16,c));data[0]=0;
 data[6]=0;assert(!ScanCompletion::parse(data,16,c));data[6]=1;
 data[7]=4;assert(!ScanCompletion::parse(data,16,c));
 puts("EBS capability TLVs, malformed bounds, warm-up, capability gating, failure latch, reset and completion parser passed");
}
