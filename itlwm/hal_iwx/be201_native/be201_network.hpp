// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
// Bounded lab traffic; no host interface or address configuration.
namespace be201 {
inline uint16_t net16(const uint8_t *p){return uint16_t((unsigned(p[0])<<8)|p[1]);}
inline uint32_t net32(const uint8_t *p){return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];}
inline void put16(uint8_t *p,unsigned n){p[0]=uint8_t(n>>8);p[1]=uint8_t(n);}
inline void put32(uint8_t *p,uint32_t n){p[0]=uint8_t(n>>24);p[1]=uint8_t(n>>16);p[2]=uint8_t(n>>8);p[3]=uint8_t(n);}
inline uint16_t ipSum(View v){unsigned sum=0;for(size_t i=0;i<v.size;i+=2)sum+=(unsigned(v.data[i])<<8)|(i+1<v.size?v.data[i+1]:0);while(sum>>16)sum=(sum&65535)+(sum>>16);return uint16_t(~sum);}
inline bool ccmpAccepted(uint32_t status){return (status&0x703)==0x203&&(status&0x40)&&!(status&0x80);}
inline bool networkView(View v,const uint8_t local[6],const uint8_t ap[6],uint16_t &type,View &body){
 if(v.size<96)return false;unsigned bytes=le16(v.data);auto f=v.data+64;unsigned fc=le16(f);if(bytes>v.size-64||bytes<32||(fc&0x430c)!=0x4208||!ccmpAccepted(le32(v.data+12))||memcmp(f+10,ap,6)||(memcmp(f+4,local,6)&&!(f[4]&1)))return false;
 unsigned off=24+((fc&128)?2:0)+((v.data[3]&32)?2:0)+8; // native RX retains eight-byte CCMP header
 if(off+8>bytes)return false;const uint8_t llc[6]={0xaa,0xaa,3,0,0,0};if(memcmp(f+off,llc,6))return false;type=net16(f+off+6);body={f+off+8,bytes-off-8};return true;
}
struct DhcpReply {unsigned message;uint32_t address,server,router;};
inline bool dhcpReply(View v,const uint8_t local[6],uint32_t xid,DhcpReply &reply){
 if(v.size<268||v.data[0]!=0x45||v.data[9]!=17||(net16(v.data+6)&0x3fff)||ipSum({v.data,20}))return false;
 unsigned len=net16(v.data+2),udp=net16(v.data+24);if(len>v.size||len<268||udp<248||udp!=len-20||net16(v.data+20)!=67||net16(v.data+22)!=68)return false;
 if(net16(v.data+26)){unsigned sum=net16(v.data+12)+net16(v.data+14)+net16(v.data+16)+net16(v.data+18)+17+udp;for(unsigned pos=20;pos<len;pos+=2)sum+=(unsigned(v.data[pos])<<8)|(pos+1<len?v.data[pos+1]:0);while(sum>>16)sum=(sum&65535)+(sum>>16);if(sum!=65535)return false;}
 auto b=v.data+28;unsigned n=udp-8;if(b[0]!=2||b[1]!=1||b[2]!=6||net32(b+4)!=xid||memcmp(b+28,local,6)||net32(b+236)!=0x63825363)return false;
 DhcpReply r{};r.address=net32(b+16);bool end=false,seenType=false,seenServer=false;
 for(unsigned pos=240;pos<n;){unsigned code=b[pos++];if(code==255){end=true;break;}if(!code)continue;if(pos==n)return false;unsigned size=b[pos++];if(size>n-pos)return false;if(code==53){if(size!=1||seenType)return false;seenType=true;r.message=b[pos];}if(code==54){if(size!=4||seenServer)return false;seenServer=true;r.server=net32(b+pos);}if(code==3&&size>=4&&!(size%4))r.router=net32(b+pos);pos+=size;}
 if(!end||!seenType||!seenServer||!r.server||(r.message!=2&&r.message!=5&&r.message!=6)||(!r.address&&r.message!=6))return false;reply=r;return true;
}
inline unsigned dhcpPayload(uint8_t *out,size_t capacity,const uint8_t local[6],uint32_t xid,bool request,uint32_t address,uint32_t server){
 const unsigned length=328;if(capacity<length||(request&&(!address||!server)))return 0;memset(out,0,length);out[0]=0x45;put16(out+2,length);out[8]=64;out[9]=17;put32(out+16,0xffffffff);put16(out+10,ipSum({out,20}));put16(out+20,68);put16(out+22,67);put16(out+24,length-20);
 auto b=out+28;b[0]=1;b[1]=1;b[2]=6;put32(b+4,xid);put16(b+10,0x8000);memcpy(b+28,local,6);put32(b+236,0x63825363);unsigned pos=240;b[pos++]=53;b[pos++]=1;b[pos++]=request?3:1;b[pos++]=61;b[pos++]=7;b[pos++]=1;memcpy(b+pos,local,6);pos+=6;
 if(request){b[pos++]=50;b[pos++]=4;put32(b+pos,address);pos+=4;b[pos++]=54;b[pos++]=4;put32(b+pos,server);pos+=4;}
 b[pos++]=55;b[pos++]=3;b[pos++]=1;b[pos++]=3;b[pos++]=6;b[pos]=255;return length;
}
inline unsigned encryptedCommand(uint8_t *out,size_t capacity,uint16_t queue,uint16_t index,const uint8_t local[6],const uint8_t ap[6],uint16_t etherType,View payload,bool fixed){
 if(payload.size>512-8||capacity<72+payload.size||index>127||!authenticationCommand(out,capacity,queue,local,ap))return 0;
 unsigned length=32+unsigned(payload.size);out[2]=uint8_t(index);out[4]=uint8_t(length);out[5]=uint8_t(length>>8);out[6]=fixed?1:0;out[7]=0;if(fixed){out[20]=0;out[21]=0x40;} // native hw_key path: ENCRYPT_DIS cleared
 out[32]=8;out[33]=0x41;memset(out+48,255,6);uint16_t sc=uint16_t((index+2)<<4);out[54]=uint8_t(sc);out[55]=uint8_t(sc>>8);const uint8_t llc[6]={0xaa,0xaa,3,0,0,0};memcpy(out+64,llc,6);put16(out+70,etherType);memcpy(out+72,payload.data,payload.size);return 8+unsigned(payload.size);
}
inline bool arpReply(View v,const uint8_t local[6],uint32_t address,uint32_t router){return v.size>=28&&net16(v.data)==1&&net16(v.data+2)==0x800&&v.data[4]==6&&v.data[5]==4&&net16(v.data+6)==2&&net32(v.data+14)==router&&!memcmp(v.data+18,local,6)&&net32(v.data+24)==address;}
inline void arpPayload(uint8_t out[28],const uint8_t local[6],uint32_t address,uint32_t router){memset(out,0,28);put16(out,1);put16(out+2,0x800);out[4]=6;out[5]=4;put16(out+6,1);memcpy(out+8,local,6);put32(out+14,address);put32(out+24,router);}
}

namespace be201 {
inline unsigned ethernetCommand(uint8_t *out,size_t capacity,uint16_t queue,uint16_t slot,uint16_t logical,const uint8_t local[6],const uint8_t ap[6],View ethernet,bool fixed){
 if(ethernet.size<14||ethernet.size>1514||capacity<58+ethernet.size||slot>127||memcmp(ethernet.data+6,local,6)||!authenticationCommand(out,capacity,queue,local,ap))return 0;
 unsigned payload=unsigned(ethernet.size)-14,body=payload+8,frame=body+24;out[2]=uint8_t(slot);out[4]=uint8_t(frame);out[5]=uint8_t(frame>>8);out[6]=fixed?1:0;out[7]=0;if(fixed){out[20]=0;out[21]=0x40;}
 out[32]=8;out[33]=0x41;memcpy(out+48,ethernet.data,6);uint16_t sequence=uint16_t(((unsigned(logical)+2)&4095)<<4);out[54]=uint8_t(sequence);out[55]=uint8_t(sequence>>8);
 const uint8_t llc[6]={0xaa,0xaa,3,0,0,0};memcpy(out+64,llc,6);out[70]=ethernet.data[12];out[71]=ethernet.data[13];memmove(out+72,ethernet.data+14,payload);return body;
}
inline bool ethernetTfd(iwl_tfh_tfd &t,uint64_t address,unsigned body){if(body<8||body>1508||address>((1ULL<<36)-64-body)||(address&4095)+64+body>4096||!commandTfd(t,address,56))return false;t.num_tbs=3;t.tbs[2].tb_len=uint16_t(body);t.tbs[2].addr=address+64;return true;}
}
