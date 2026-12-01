#include "itlwm/hal_iwx/BE201NormalQoS.hpp"
#include <cassert>
#include <initializer_list>
#include <cstdio>
#include <cstring>
int main(){
 unsigned char f[1600]{},old[1600];unsigned n;
 for(unsigned seq=0;seq<4096;++seq){
  for(unsigned len: {32U,100U,1518U}){
   memset(f,0,sizeof(f));f[0]=8;f[1]=0x41;
   for(unsigned i=24;i<len;++i)f[i]=static_cast<unsigned char>(i*19);
   memcpy(old,f,sizeof(f));n=len;
   assert(be201NormalQoS(f,n,sizeof(f),seq)&&n==len+2);
   assert(f[0]==0x88&&f[24]==0&&f[25]==0);
   assert(((unsigned(f[23])<<8)|f[22])==seq<<4);
   assert(!memcmp(f+26,old+24,len-24));
   assert(!memcmp(f+1,old+1,21));
  }
 }
 for(unsigned len=0;len<32;++len){n=len;memcpy(old,f,sizeof(f));assert(!be201NormalQoS(f,n,sizeof(f),0)&&n==len&&!memcmp(old,f,sizeof(f)));}
 for(unsigned kind=0;kind<6;++kind){
  memset(f,0,sizeof(f));f[0]=8;f[1]=0x41;n=100;
  if(kind==0)f[0]=0x88; // already QoS
  if(kind==1)f[1]=1; // no protected bit
  if(kind==2)f[1]=0x42; // not ToDS
  if(kind==3)f[16]=1; // multicast
  if(kind==4){const unsigned char e[]={0xaa,0xaa,3,0,0,0,0x88,0x8e};memcpy(f+24,e,8);}
  memcpy(old,f,sizeof(f));assert(!be201NormalQoS(f,n,kind==5?101:sizeof(f),0));assert(n==100&&!memcmp(old,f,sizeof(f)));
 }
 puts("PASS normal QoS: all4096 sequences, wrap encoding, payload/address preservation, EAPOL/group/short/capacity guards");
}
