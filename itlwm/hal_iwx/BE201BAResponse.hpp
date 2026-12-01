#pragma once
#include "be201_native/be201_rings.hpp"
// Linux iwl_compressed_ba_notif v4/v6/v7:32-byte header,8-byte TFD entries.
// Reclaim uses firmware queue index, not the on-air BA sequence/bitmap.
struct BE201BAResponse {
 const unsigned char *entries=nullptr;unsigned count=0,station=0,rate=0,retries=0;
 static unsigned le16(const unsigned char *p){return unsigned(p[0])|(unsigned(p[1])<<8);}
 static unsigned le32(const unsigned char *p){return le16(p)|(le16(p+2)<<16);}
 static bool parse(const unsigned char *p,unsigned bytes,BE201BAResponse &out){
  if(!p || bytes<32)return false;
  unsigned n=le16(p+28),ratid=le16(p+30);
  if(n>(bytes-32)/8)return false;
  unsigned used=32+n*8;
  if(ratid>(bytes-used)/4)return false;
  out={p+32,n,p[4],le32(p+24),p[7]};return true;
 }
 unsigned reclaim(unsigned queue,be201::TxWindow &window) const{
  if(station!=1 || !queue)return 0; // Current native backend has one peer STA.
  unsigned total=0;
  for(unsigned i=0;i<count;++i){auto p=entries+i*8;
   if(le16(p)==queue)total+=window.finish(le16(p+2));
  }
  return total;
 }
};
