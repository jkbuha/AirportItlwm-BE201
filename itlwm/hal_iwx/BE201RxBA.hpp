#pragma once
#include <string.h>
// Linux mld RX_BAID_ALLOCATION_CONFIG_CMD v2, DATA_PATH_GROUP opcode0x16.
struct BE201RxBA {
 unsigned char bytes[16]{};
 static void put(unsigned char*p,unsigned n,unsigned count){for(unsigned i=0;i<count;++i)p[i]=static_cast<unsigned char>(n>>(8*i));}
 static unsigned le16(const unsigned char*p){return unsigned(p[0])|(unsigned(p[1])<<8);}
 static unsigned le32(const unsigned char*p){return le16(p)|(le16(p+2)<<16);}
 bool add(unsigned tid,unsigned ssn,unsigned window){
  memset(bytes,0,sizeof(bytes));if(tid>15 || ssn>4095 || !window || window>64)return false;
  put(bytes+4,2,4);bytes[8]=static_cast<unsigned char>(tid);put(bytes+12,ssn,2);put(bytes+14,window,2);return true;
 }
 bool remove(unsigned tid){
  memset(bytes,0,sizeof(bytes));if(tid>15)return false;
  put(bytes,2,4);put(bytes+4,2,4);put(bytes+8,tid,4);return true;
 }
 static bool reply(const unsigned char*p,unsigned bytes,unsigned &id){if(!p || bytes!=4 || le32(p)>=32)return false;id=le32(p);return true;}
 static bool forward(unsigned from,unsigned to){unsigned n=(to-from)&4095;return n && n<2048;}
 // Align software before admission when firmware has already advanced beyond
 // our receive window. Cap the pre-release at this MPDU's sequence; applying
 // NSSN=SN+1 first would discard the very frame we are about to admit.
 static bool preAdvance(unsigned start,unsigned window,unsigned sn,unsigned nssn,unsigned &target){
  if(start>4095 || sn>4095 || nssn>4095 || !window || window>64)return false;
  unsigned frameDistance=(sn-start)&4095,releaseDistance=(nssn-start)&4095;
  if(frameDistance<window || frameDistance>=2048 || !releaseDistance || releaseDistance>=2048)return false;
  target=(start+(frameDistance<releaseDistance?frameDistance:releaseDistance))&4095;
  return true;
 }
 struct Release {unsigned id=127,nssn=0,station=1,tid=16;};
 static bool release(unsigned opcode,const unsigned char*p,unsigned bytes,Release&out){
  if(!p)return false;Release v{};
  if(opcode==0xc3){if(bytes<4)return false;v.id=p[0];v.nssn=le16(p+2);if(v.nssn>4095)return false;}
  else if(opcode==0xc2){if(bytes<8)return false;unsigned a=le32(p),b=le32(p+4);v.station=(a>>4)&31;v.tid=a&15;v.id=(b>>24)&63;v.nssn=b&4095;}
  else return false;
  if(v.id>=32 || v.station!=1)return false;out=v;return true;
 }
};
