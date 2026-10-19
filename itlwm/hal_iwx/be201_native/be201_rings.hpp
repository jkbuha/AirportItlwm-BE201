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
// Native non-aggregated replies can reclaim multiple previously acknowledged frames.
// Keep at most 32 outstanding descriptors within the configured 128-slot window.
struct TxWindow {
 static constexpr unsigned limit=32;
 unsigned next=0,completed=0,submitted=0,reclaimed=0,pending=0,peak=0;
 bool canSubmit()const{return pending<limit;}
 bool begin(unsigned &logical,unsigned &slot){if(!canSubmit())return false;logical=next;slot=next&127;next=(next+1)&65535;++pending;++submitted;if(pending>peak)peak=pending;return true;}
 unsigned finish(unsigned ssn){ssn&=65535;unsigned count=(ssn-completed)&65535;if(!count||count>pending)return 0;completed=ssn;pending-=count;reclaimed+=count;return count;}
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
