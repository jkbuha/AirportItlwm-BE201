#include "itlwm/hal_iwx/BE201BeaconRates.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace be201_airport;
static unsigned make(uint8_t *r,bool ofdm,bool reportedFcs=true){
 memset(r,0,256);r[12]=3;r[2]=reportedFcs?0x20:0;r[42]=ofdm?1:4;r[64]=0x80;
 r[80]=0x02;r[81]=0x11;r[82]=0x22;r[83]=0x33;r[84]=0x44;r[85]=7;
 r[96]=100;unsigned p=100;r[p++]=1;r[p++]=8;
 const uint8_t o[]={0x8c,18,0x98,36,0xb0,72,96,108};
 const uint8_t c[]={0x82,0x84,0x8b,0x96,36,48,72,108};memcpy(r+p,ofdm?o:c,8);p+=8;
 if(!ofdm){r[p++]=50;r[p++]=4;const uint8_t ext[]={12,18,24,96};memcpy(r+p,ext,4);p+=4;}
 r[p++]=3;r[p++]=1;r[p++]=r[42];p+=4;unsigned length=p-64;r[0]=length;r[1]=length>>8;return p;
}
int main(){uint8_t r[256];BeaconRates value;unsigned checks=0;
 for(bool ofdm:{false,true})for(bool flags:{false,true}){
  unsigned bytes=make(r,ofdm,flags);assert(beaconRates(r,bytes,value));
  assert(value.legacy==(ofdm?0xff0U:0xfffU));assert(value.basic==(ofdm?0x150U:0xfU));checks+=3;
  for(unsigned n=0;n<bytes;++n){assert(!beaconRates(r,n,value));++checks;}
  r[101]=9;assert(!beaconRates(r,bytes,value));r[101]=8;
  r[102]=0xff;assert(!beaconRates(r,bytes,value));r[102]=ofdm?0x8c:0x82;
  r[42]=14;assert(!beaconRates(r,bytes,value));checks+=3;
 }
 unsigned bytes=make(r,true);BeaconRateCache cache;const uint8_t mac[]={0x02,0x11,0x22,0x33,0x44,7};
 assert(cache.observe(r,bytes,100));assert(cache.find(mac,1,100)->basic==0x150);
 assert(!cache.find(mac,4,100));assert(!cache.find(mac,1,99));assert(cache.find(mac,1,30000000100ULL));assert(!cache.find(mac,1,30000000101ULL));checks+=6;
 assert(cache.observe(r,bytes,40000000000ULL));assert(cache.find(mac,1,40000000001ULL));
 for(unsigned i=0;i<32;++i){r[85]=uint8_t(20+i);assert(cache.observe(r,bytes,50000000000ULL+i));++checks;}
 assert(!cache.find(mac,1,50000000032ULL));checks+=3;
 // Malformed IE lengths never write outside the supplied RX record.
 bytes=make(r,true);for(unsigned n=0;n<256;++n){r[101]=n;bool accepted=beaconRates(r,bytes,value);assert(!accepted || n==8);++checks;}
 printf("Beacon basic-rate cache checks passed: %u; OFDM/CCK, FCS, truncation, IE bounds and expiry\n",checks);
}
