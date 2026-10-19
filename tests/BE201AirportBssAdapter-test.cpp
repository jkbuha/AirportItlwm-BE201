#include <cstdint>
#include <cassert>
#include <cstring>
#include <cstdio>
#define IEEE80211_RATE_MAXSIZE 15
#define IEEE80211_RATE_VAL 127
#define IEEE80211_RATE_BASIC 128
#define IEEE80211_CAPINFO_SHORT_PREAMBLE 32
#define IEEE80211_CAPINFO_SHORT_SLOTTIME 1024
struct ieee80211_channel {unsigned index;};
struct ieee80211_rateset {unsigned rs_nrates;uint8_t rs_rates[15];};
struct ieee80211com {uint8_t ic_myaddr[6];};
struct ieee80211_node {ieee80211_channel *ni_chan;ieee80211_rateset ni_rates;uint8_t ni_bssid[6];unsigned ni_associd,ni_intval,ni_dtimperiod,ni_capinfo;uint8_t *ni_rsnie_tlv=nullptr;unsigned ni_rsnie_tlv_len=0;};
inline unsigned ieee80211_chan2ieee(ieee80211com*,ieee80211_channel *channel){return channel->index;}
#include "itlwm/hal_iwx/BE201AirportBssAdapter.hpp"
int main(){
 ieee80211com ic{{0x02,0x11,0x22,0x33,0x44,0x55}};ieee80211_channel channel{1};
 ieee80211_node node{&channel,{8,{12,18,24,36,48,72,96,108}},{0x02,0x11,0x22,0x33,0x44,7},0,100,3,1024};
 be201_airport::Bss bss;assert(!be201AirportBss(&ic,&node,bss));assert(bss.legacyRates==0xff0 && !bss.basicRates);
 uint8_t rx[128]={};rx[0]=51;rx[2]=0x20;rx[12]=3;rx[42]=1;rx[64]=0x80;memcpy(rx+80,node.ni_bssid,6);rx[96]=100;
 rx[100]=1;rx[101]=8;const uint8_t advertised[]={0x8c,18,0x98,36,0xb0,72,96,108};memcpy(rx+102,advertised,8);rx[110]=3;rx[111]=1;rx[112]=1;rx[0]=53;
 be201_airport::BeaconRateCache cache;assert(cache.observe(rx,117,100));
 assert(be201AirportBss(&ic,&node,bss,&cache,101));assert(bss.basicRates==0x150 && bss.legacyRates==0xff0);
 be201_mac::iwl_link_config_cmd link;assert(be201_airport::link(link,bss,true,false));assert(!link.cck_rates && link.ofdm_rates==0x15);
 assert(!be201AirportBss(&ic,&node,bss,&cache,30000000101ULL));
 node.ni_bssid[5]=8;assert(!be201AirportBss(&ic,&node,bss,&cache,101));
 node.ni_bssid[5]=7;node.ni_rsnie_tlv=rx+100;node.ni_rsnie_tlv_len=13;
 unsigned source=0;assert(be201AirportBss(&ic,&node,bss,nullptr,30000000101ULL,&source));assert(source==1 && bss.basicRates==0x150);
 for(unsigned i=0;i<40;++i){rx[85]=uint8_t(i+20);assert(cache.observe(rx,117,200+i));}
 assert(!cache.find(node.ni_bssid,1,300));
 assert(be201AirportBss(&ic,&node,bss,&cache,300,&source));assert(source==1 && bss.basicRates==0x150);
 node.ni_rsnie_tlv_len=1;assert(!be201AirportBss(&ic,&node,bss,&cache,300,&source));
 rx[85]=7;assert(cache.observe(rx,117,301));assert(be201AirportBss(&ic,&node,bss,&cache,302,&source));assert(source==2);
 puts("PASS: negotiated OFDM node with erased basic flags recovers only its fresh AP-advertised 6/12/24 Mbps basic rates");
}
