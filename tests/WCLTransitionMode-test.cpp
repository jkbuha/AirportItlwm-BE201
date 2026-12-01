#include "AirportItlwm/WCL/WCL.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
#include <algorithm>
static std::vector<uint8_t> packet(std::initializer_list<uint8_t> akms,uint16_t caps=0x80){
 std::vector<uint8_t> v={48,0,1,0,0,15,172,4,1,0,0,15,172,4,uint8_t(akms.size()),0};
 for(auto a:akms)v.insert(v.end(),{0,15,172,a});
 v.insert(v.end(),{uint8_t(caps),uint8_t(caps>>8),0,0,0,15,172,6}); // capabilities, PMKID count, group-management cipher
 v[1]=uint8_t(v.size()-2);v.insert(v.end(),{244,1,0x20,0,3,'a','p','1'});return v;
}
static bool hasIE(const std::vector<uint8_t>&v,unsigned id){for(size_t p=0;p<v.size();p+=size_t(v[p+1])+2)if(v[p]==id)return true;return false;}
int main(){
 unsigned cases=0;
 for(auto a:{packet({2,8}),packet({2,24}),packet({2,6,8}),packet({2,6,24})}){
  auto source=a;auto n=AirportWCL::selectWPA2TransitionMode(a.data(),a.size());a.resize(n);assert(AirportWCL::validIEs(a.data(),n));assert(!hasIE(a,244));assert(hasIE(a,0));assert(AirportWCL::read16(a.data()+14)==1);assert(a[19]==2);assert(AirportWCL::read16(a.data()+20)==0x80);
  // Retain the complete capabilities/PMKID/group-management tail byte-for-byte.
  assert(std::equal(a.begin()+20,a.begin()+28,source.begin()+16+4*source[14]));++cases;
 }
 for(auto a:{packet({6,8}),packet({6,24}),packet({8}),packet({24}),packet({2}),packet({2,8,1}),packet({2,8},0xc0),packet({2,24},0)}){
  auto source=a;auto n=AirportWCL::selectWPA2TransitionMode(a.data(),a.size());assert(n==a.size()&&a==source);++cases;
 }
 auto source=packet({2,6,24});
 for(size_t n=0;n<=source.size();++n){
  std::vector<uint8_t> b(n+2,0xa5);std::copy_n(source.begin(),n,b.begin()+1);auto copy=b;
  bool valid=AirportWCL::validIEs(b.data()+1,n);auto out=AirportWCL::selectWPA2TransitionMode(b.data()+1,n);assert(out<=n&&b.front()==0xa5&&b.back()==0xa5);if(!valid)assert(b==copy);++cases;
 }
 for(unsigned count=0;count<256;++count){auto a=source;a[14]=uint8_t(count);auto original=a;auto out=AirportWCL::selectWPA2TransitionMode(a.data(),a.size());assert(out<=a.size());if(count!=3)assert(a==original);++cases;}
 printf("PASS %u WCL transition cases: PSK/H2E, RSNXE scope, mandatory PMF, SHA256-only, bounds and preserved RSN tail\n",cases);
}
