// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
// BZ 64-byte RX descriptor -> retained 802.11 header/body spans.
// Pure validation; transport must keep this DMA buffer owned until copy finishes.
struct BE201RxView {
 const unsigned char *header,*body;unsigned headerBytes,bodyBytes;bool hardwareCcmp;
 static unsigned le16(const unsigned char *p){return unsigned(p[0])|(unsigned(p[1])<<8);}
 static unsigned le32(const unsigned char *p){return le16(p)|(le16(p+2)<<16);}
 static bool parse(const unsigned char *record,unsigned size,BE201RxView &out){
  if(!record||size<88)return false;unsigned n=le16(record),status=le32(record+12);const auto f=record+64;
  if(n>size-64||n<24||(status&3)!=3)return false;unsigned fc=le16(f),type=fc&12;
  if((fc&3)||(type!=0&&type!=8))return false;unsigned hdr=24;if(type==8){if((fc&0x300)==0x300)hdr+=6;if(fc&128){hdr+=2;if(fc&0x8000)hdr+=4;}}
  unsigned pad=(record[3]&32)?2:0,tail=(record[2]>>4)*2;
  if(hdr+pad+tail>n)return false;bool hw=false;
  if(fc&0x4000){ // PMF/other ciphers intentionally remain outside the first adapter.
   if(type!=8||(status&0x740)!=0x240||(status&0x80)||n<hdr+pad+tail+8)return false;hw=true;
  }
  out={f,f+hdr+pad,hdr,n-hdr-pad-tail,hw};return true;
 }
};
