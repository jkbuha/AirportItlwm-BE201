"""Execute production Fast Lane method and AKM selection with bounded mocks."""
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1]
s=(r/'AirportItlwm/WCL/WCL.cpp').read_text();a=s.index('IOReturn AirportItlwmSkywalkInterface::setWCL_UPDATE_FAST_LANE(');fast=s[a:s.index('\nIOReturn AirportItlwmSkywalkInterface::getWCL_LOW_LATENCY_INFO',a)]
s=(r/'itl80211/openbsd/net80211/ieee80211_node.c').read_text();a=s.index('    /* filter out unsupported AKMPs */');akm=s[a:s.index('    /* filter out unsupported pairwise ciphers */',a)]
code=r'''
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
using IOReturn=int;constexpr int kIOReturnBadArgument=-1,kIOReturnSuccess=0;
struct apple80211_fastlane{uint8_t flags[2];};
struct AirportItlwmSkywalkInterface{IOReturn setWCL_UPDATE_FAST_LANE(apple80211_fastlane*);};
FAST
constexpr unsigned IEEE80211_AKM_PSK=1,IEEE80211_AKM_SHA256_PSK=2,IEEE80211_AKM_SHA256_8021X=4,IEEE80211_AKM_8021X=8;
constexpr unsigned IEEE80211_F_PSK=1,IEEE80211_C_MFP=2,IEEE80211_PROTO_RSN=1,IEEE80211_NODE_PMKID=4,IEEE80211_PMKID_LEN=16;
struct IC{unsigned ic_rsnakms=15,ic_flags=1,ic_caps=0;};
struct NI{unsigned ni_rsnakms=0,ni_rsnprotos=1,ni_flags=0;uint8_t ni_pmkid[16]={};};
struct PMK{uint8_t pmk_pmkid[16]={};};PMK*ieee80211_pmksa_find(IC*,NI*,void*){return nullptr;}
static unsigned select(unsigned offered,unsigned available,bool mfp,bool personal=true){IC value;NI node;value.ic_rsnakms=available;value.ic_caps=mfp?IEEE80211_C_MFP:0;value.ic_flags=personal?IEEE80211_F_PSK:0;node.ni_rsnakms=offered;auto ic=&value;auto ni=&node;PMK*pmk=nullptr;
AKM
return ni->ni_rsnakms;}
int main(){
 AirportItlwmSkywalkInterface f;assert(f.setWCL_UPDATE_FAST_LANE(nullptr)==kIOReturnBadArgument);
 for(unsigned a=0;a<256;++a)for(unsigned b=0;b<256;++b){apple80211_fastlane d{{uint8_t(a),uint8_t(b)}};assert(f.setWCL_UPDATE_FAST_LANE(&d)==0);assert(d.flags[0]==a&&d.flags[1]==b);}
 assert(select(3,3,false)==IEEE80211_AKM_PSK);assert(select(3,3,true)==IEEE80211_AKM_SHA256_PSK);
 assert(select(1,3,false)==IEEE80211_AKM_PSK);assert(select(2,3,false)==IEEE80211_AKM_SHA256_PSK); // never invent unoffered ordinary PSK
 assert(select(3,1,false)==IEEE80211_AKM_PSK);assert(select(3,2,false)==IEEE80211_AKM_SHA256_PSK);
 assert(select(12,12,false,false)==IEEE80211_AKM_SHA256_8021X);assert(select(8,12,false,false)==IEEE80211_AKM_8021X);
 puts("PASS 65536 actual Fast Lane inputs and actual AKM selection: null/error scope, no mutation, optional-MFP and unoffered-AKM controls");
}
'''.replace('\nFAST\n','\n'+fast+'\n').replace('AKM\n',akm+'\n')
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True);subprocess.run([str(p/'test')],check=True)
