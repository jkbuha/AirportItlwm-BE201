#pragma once
#include <string.h>
// Non-aggregated, normal-ACK, TID0 protected STA data only. No EAPOL/PMF.
inline bool be201NormalQoS(unsigned char *f,unsigned &bytes,unsigned capacity,unsigned sequence){
 if(!f || bytes<32 || bytes>capacity || capacity-bytes<2 || sequence>4095)return false;
 unsigned fc=unsigned(f[0])|(unsigned(f[1])<<8);
 if((fc&0x00ff)!=0x08 || (fc&0x0300)!=0x0100 || !(fc&0x4000) || (fc&0x8000))return false;
 const unsigned char eapol[]={0xaa,0xaa,3,0,0,0,0x88,0x8e};
 if(!memcmp(f+24,eapol,8))return false;
 // In infrastructure ToDS frames, address3 is the final Ethernet destination.
 if(f[16]&1)return false;
 memmove(f+26,f+24,bytes-24);f[0]|=0x80;
 f[24]=f[25]=0; // TID0, normal ACK, no A-MSDU.
 f[22]=static_cast<unsigned char>(sequence<<4);f[23]=static_cast<unsigned char>(sequence>>4);
 bytes+=2;return true;
}
