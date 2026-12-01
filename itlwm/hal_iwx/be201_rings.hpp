// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
namespace be201 {
// BZ uses 16-bit logical TX pointers and a configured 128-entry DMA window.
// All operations occur on the serialized native worker. Reclaim follows FW SSN.
struct TxProgress {
 unsigned next=0,completed=0,submitted=0,reclaimed=0;
 bool pending=false;unsigned completion=0;
 bool begin(unsigned &logical,unsigned &slot){if(pending)return false;logical=next;slot=next&127;completion=(next+1)&65535;next=completion;pending=true;++submitted;return true;}
 bool finish(unsigned ssn){if(!pending||(ssn&65535)!=completion)return false;completed=completion;pending=false;++reclaimed;return true;}
};
// Native BZ RX pointer updates use multiples of eight and reserve eight slots.
struct RxProgress {
 unsigned read=0,write=8184,published=8184,total=0,publications=0,wraps=0;
 bool available(unsigned head)const{return head<8192&&head!=read;}
 bool recycle(unsigned id,unsigned &slot,unsigned &publish){if(!id||id>8192)return false;slot=write;write=(write+1)&8191;read=(read+1)&8191;++total;if(!write)++wraps;publish=write&~7U;return true;}
 bool needsPublish()const{return (write&~7U)!=published;}
 void didPublish(){published=write&~7U;++publications;}
};
}
