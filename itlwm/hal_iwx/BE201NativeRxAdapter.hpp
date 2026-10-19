// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include "BE201RxView.hpp"
#include "be201_native/be201_rings.hpp"
// Native receive boundary; attached to the firmware worker.
// Call on the existing net80211 command gate, not the interrupt filter.
// Preserve the CCMP IV/Protected bit: existing ieee80211_input_hwdecrypt
// performs PN replay checks and strips the IV. Do not duplicate that stack.
inline bool be201ReceiveIntoNet80211(IOEthernetController *controller,
 struct ieee80211com *ic,const unsigned char *record,unsigned bytes,
 struct ieee80211_rxinfo info,struct mbuf_list *frames){
 if(!controller||!ic||!frames)return false;BE201RxView view{};
 if(!BE201RxView::parse(record,bytes,view))return false;
 unsigned subtype=view.header[0]&0xfc;
 if(view.headerBytes==24 && (subtype==0x80 || subtype==0x50) && !(record[2]>>4)) {
  if(view.bodyBytes<16)return false;
  view.bodyBytes-=4; // native management RX retains FCS even with zero tail flags
 }
 mbuf_t packet=controller->allocatePacket(view.headerBytes+view.bodyBytes);
 if(!packet)return false;
 // Captured BZ padded CCMP frames: MAC | IV(8) | pad(2) | payload.
 // Keep IV intact for net80211 replay checks; remove only descriptor padding.
 unsigned iv=(view.hardwareCcmp && (record[3]&0x20))?8:0;
 if(mbuf_copyback(packet,0,view.headerBytes,view.header,MBUF_DONTWAIT)||
    (iv && mbuf_copyback(packet,view.headerBytes,iv,view.header+view.headerBytes,MBUF_DONTWAIT)) ||
    mbuf_copyback(packet,view.headerBytes+iv,view.bodyBytes-iv,view.body+iv,MBUF_DONTWAIT)){
  mbuf_freem(packet);return false;
 }
 if(view.hardwareCcmp)info.rxi_flags|=IEEE80211_RXI_HWDEC;
 else info.rxi_flags&=~IEEE80211_RXI_HWDEC;
 auto header=mtod(packet,struct ieee80211_frame *);
 auto node=ieee80211_find_rxnode(ic,header);
 if(!node){mbuf_freem(packet);return false;}
 ieee80211_inputm(&ic->ic_ac.ac_if,packet,node,&info,frames);
 ieee80211_release_node(ic,node);return true;
}
