"""Actual CAM wire builder, firmware API and gated authorization integration."""
from pathlib import Path
import os,re,subprocess,tempfile,zlib
r=Path(__file__).resolve().parents[1];s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
def function(name):
 a=s.index('    int '+name+'(){');b=s.index('{',a);depth=1;i=b+1
 while depth:
  if s[i]=='{':depth+=1
  elif s[i]=='}':depth-=1
  i+=1
 return s[a:i]+'\n'
methods=function('configureMacPower')+function('authorize')
fixture=r'''
#include "itlwm/hal_iwx/be201_native/be201_wire.hpp"
#include "itlwm/hal_iwx/BE201NativeBss.hpp"
#include <cassert>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include <functional>
struct BE201Log{template<class...A>static void append(const char*,A...) {}};
struct State{
 uint8_t vhtRejectedPeer[6]{};
 bool associated=true,authorized=false,macPowerApplied=false;
 unsigned macPowerUpdates=0,macPowerFailures=0,macPowerStale=0,macKeepAlive=0,tlcFlags=0,chains=3;
 int failure=0,macPowerLastResult=0;uint64_t transitionGeneration=1;
 be201_airport::Bss bss{{2,1,2,3,4,5},{2,6,7,8,9,10},108,1,100,3,0xff0,0x150,true,true};
 struct Call{unsigned opcode,group;std::vector<uint8_t>bytes;};std::vector<Call>calls;
 std::function<void()>hook;unsigned failedOpcode=0;int status=0;
 int command(unsigned op,unsigned group,void*data,unsigned bytes){
  calls.push_back({op,group,std::vector<uint8_t>((uint8_t*)data,(uint8_t*)data+bytes)});
  if(op==0xa9 && hook)hook();return op==failedOpcode?status:0;
 }
 void publish(){}void publishLog(){}
'''+methods+r'''
};
int main(int argc,char**argv){
 for(unsigned beacon:{1U,100U,1000U,65535U})for(unsigned dtim:{0U,1U,3U,255U}){
  be201::MacPowerConfigV3 p;memset(&p,0xff,sizeof p);assert(be201::macPowerCam(p,beacon,dtim));
  unsigned expect=unsigned((uint64_t(3)*beacon*(dtim?dtim:1)*1024+999999)/1000000);if(expect<25)expect=25;
  assert(sizeof p==20&&be201::le16(&p.keepAliveSeconds)==expect);
  auto raw=(uint8_t*)&p;for(unsigned i=0;i<20;++i)if(i!=6&&i!=7)assert(raw[i]==0);
 }
 for(auto params:{std::pair<unsigned,unsigned>{0,1},{65536,1},{100,256}}){be201::MacPowerConfigV3 p;assert(!be201::macPowerCam(p,params.first,params.second));}
 {State s;assert(!s.authorize()&&s.authorized&&s.macPowerApplied&&s.macKeepAlive==25&&s.macPowerUpdates==1);
 assert(s.calls.size()==4&&s.calls[0].opcode==8&&s.calls[1].opcode==10&&s.calls[2].opcode==0xa9&&s.calls[2].group==1&&s.calls[3].opcode==15);
 assert(s.calls[2].bytes.size()==20&&s.calls[2].bytes[6]==25);}
 for(unsigned fail:{8U,10U,0xa9U,15U}){State s;s.failedOpcode=fail;s.status=EIO;assert(s.authorize()==EIO&&!s.authorized);assert(s.calls.back().opcode==fail);if(fail==0xa9)assert(s.macPowerFailures==1&&!s.macPowerApplied&&!s.macKeepAlive);}
 for(int scenario=0;scenario<3;++scenario){State s;s.hook=[&]{if(scenario==0)++s.transitionGeneration;else if(scenario==1)s.associated=false;else s.bss.peer[5]^=1;};assert(s.authorize()==ECANCELED&&!s.authorized&&!s.macPowerApplied&&s.macPowerUpdates==0&&s.macPowerStale==1);assert(s.calls.back().opcode==0xa9);}
 {State s;s.bss.beaconTU=0;assert(s.configureMacPower()==EINVAL&&s.calls.empty());s.bss.beaconTU=100;s.associated=false;assert(s.configureMacPower()==EINVAL&&s.calls.empty());}
 {State s;uint8_t mcs[]={255,255};s.bss.ht=be201_airport::ht20Profile(mcs,2,12|32,23);
 assert(be201_airport::vhtProfile(s.bss.vht,65520,2,16|32,2,108,106,0));s.failedOpcode=15;s.status=EIO;
 assert(s.authorize()==EIO&&!s.authorized&&!memcmp(s.vhtRejectedPeer,s.bss.peer,6));}
 assert(argc==2);std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t>image{std::istreambuf_iterator<char>(f),{}};unsigned version=0;
 assert(be201::firmwareCommandVersion({image.data(),image.size()},0xa9,1,version)&&version==3);
 puts("PASS actual CAM v3 bytes/keepalive bounds, embedded API3, authorization ordering, failed command gate and stale-AP completions");
}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.cpp').write_text(fixture)
 image=zlib.decompress(bytes(int(x,16)for x in re.findall(r'0x([0-9a-fA-F]{2})',(r/'itlwm/hal_iwx/be201_native/firmware106.inc').read_text())))
 (p/'fw.bin').write_bytes(image)
 subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test'),str(p/'fw.bin')],env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'),check=True)
engine=(r/'itlwm/hal_iwx/BE201NativeEngine.hpp').read_text();assert 'firmwareCommandVersion({image,size},0xa9,1,macPowerVersion)&&macPowerVersion==3' in engine
