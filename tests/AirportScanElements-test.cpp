#include "AirportItlwm/AirportScanElements.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
int main(){
 const uint8_t source[]={0,3,'a','p','1',48,2,1,0,221,4,0,0x50,0xf2,1,1,1,12};
 unsigned checks=0;
 for(size_t cap=0;cap<40;++cap){
  std::vector<uint8_t> out(cap+2,0xa5);size_t n=airportCopyScanIEs(out.data()+1,cap,source,sizeof(source));
  assert(n<=cap && out.front()==0xa5 && out.back()==0xa5);
  for(size_t pos=0;pos<n;){assert(n-pos>=2);size_t bytes=out[pos+2]+2;assert(bytes<=n-pos);pos+=bytes;}
  if(cap>=4 && cap<sizeof(source))assert(out[1]==48);
  if(cap>=sizeof(source))assert(n==sizeof(source) && !memcmp(out.data()+1,source,n)); // RSN remains first, ahead of non-security IEs.
  ++checks;
 }
 // RSN after >1024 bytes of vendor IEs must survive the Apple buffer bound.
 std::vector<uint8_t> large;
 for(unsigned i=0;i<6;++i){large.push_back(221);large.push_back(250);large.insert(large.end(),250,0x77);}
 large.insert(large.end(),source+5,source+9);
 uint8_t out[1024]{};size_t n=airportCopyScanIEs(out,sizeof(out),large.data(),large.size());
 assert(n<=sizeof(out) && out[0]==48 && out[1]==2 && out[2]==1);++checks;
 // A truncated element and a one-byte trailer are never exported.
 const uint8_t broken[]={48,2,1,0,221,10,1};
 assert(airportCopyScanIEs(out,sizeof(out),broken,sizeof(broken))==4);++checks;
 assert(airportCopyScanIEs(out,sizeof(out),source,10)==9);++checks;
 assert(!airportCopyScanIEs(nullptr,1,source,sizeof(source)));++checks;
 printf("PASS scan IE export: %u boundary/security-priority checks\n",checks);
}
