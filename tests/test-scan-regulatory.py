"""Actual State callback, actual engine invalidation dispatch and embedded ABI."""
from pathlib import Path
import os,re,subprocess,tempfile,zlib
r=Path(__file__).resolve().parents[1]
s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
method=s[s.index('    void regulatory('):s.index('    struct Ready {')]
refresh=s[s.index('    void refreshRegulatory(){'):s.index('    int startScan(){')]
engine=(r/'itlwm/hal_iwx/BE201NativeEngine.hpp').read_text()
a=engine.index('                            // Firmware changed its regulatory source:')
dispatch=engine[a:engine.index('                            if (booted && commandPending',a)]
fixture=r'''
#include "itlwm/hal_iwx/be201_native/be201_wire.hpp"
#include <cassert>
#include <fstream>
#include <vector>
#include <iterator>
#include <cstdio>
#include <functional>
#include "itlwm/hal_iwx/BE201CommandMailbox.hpp"
#include <cerrno>
using IOReturn=int;constexpr int kIOReturnSuccess=0;struct OSObject{};
struct BE201Log{template<class...A>static void append(const char*,A...){}};
struct Gate{template<class F>int runAction(F f,void*a){return f(nullptr,a,nullptr,nullptr,nullptr);}};
struct Base{virtual void regulatory(const uint8_t*,unsigned,unsigned){}};
struct State:Base{
 be201::ScanRegulatory scanRegulatory;be201::ScanMccHint regulatoryHint;
 unsigned regulatoryEvents=0,published=0,regulatoryVersion=0,regulatoryIgnored=0,regulatoryRefreshes=0,regulatoryRefreshFailures=0,regulatoryStale=0;
 uint64_t regulatoryEpoch=1,regulatoryAttemptEpoch=0,transitionGeneration=1;
 bool regulatoryLarSupported=false,associated=false,readyFlag=true,closing=false,regulatoryRefreshing=false;uint8_t nvm[488]{};
 struct Commands{
  std::function<void()>hook;std::vector<uint8_t>response;uint8_t last[28]{};unsigned calls=0;int result=0;
  int exchangeReply(unsigned op,unsigned group,void*request,unsigned bytes,BE201CommandMailbox::Response &out){
   assert(op==0xc8 && group==1 && bytes==28);++calls;memcpy(last,request,28);
   if(hook)hook();assert(response.size()<=512);out.bytes=response.size();memcpy(out.payload,response.data(),response.size());return result;
  }
 }commands;
 Gate g;Gate*gate(){return &g;}void publish(){++published;}void publishLog(){}
'''+method+refresh+r'''
};
unsigned mccLength=999;
void receive(bool booted,const uint8_t *packet,Base &callbacks,unsigned length=8){
'''+dispatch+r'''
}
int main(int argc,char**argv){
 assert(argc==2);std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t>image{std::istreambuf_iterator<char>(f),{}};
 assert(be201::firmwareLarSupported({image.data(),image.size()}));
 unsigned command=0,notification=0;
 assert(be201::firmwareCommandVersion({image.data(),image.size()},0xc8,1,command)&&command==1);
 assert(be201::firmwareCommandVersion({image.data(),image.size()},0xc8,1,notification,true)&&notification==9);
 uint8_t reply[24+110*4]{};reply[4]='B';reply[5]='G';reply[16]=16;reply[20]=110;
 State s;s.regulatory(reply,sizeof reply,notification);assert(s.scanRegulatory.valid&&s.regulatoryEvents==1&&s.published==1);
 uint8_t packet[12]{};packet[4]=0xc9;packet[5]=1;packet[8]='B';packet[9]='G';packet[10]=2;
 receive(false,packet,s);assert(s.scanRegulatory.valid && !mccLength);
 packet[5]=2;receive(true,packet,s);assert(s.scanRegulatory.valid);
 packet[5]=1;receive(true,packet,s);assert(!s.scanRegulatory.valid&&s.regulatoryEvents==2);
 s.regulatory(reply,sizeof reply,notification);assert(s.scanRegulatory.valid);
 packet[5]=0;receive(true,packet,s);assert(!s.scanRegulatory.valid);
 s.regulatory(reply,sizeof reply,notification);
 s.regulatory(reply,sizeof reply-1,notification);assert(!s.scanRegulatory.valid);
 s.regulatory(reply,sizeof reply,8);assert(!s.scanRegulatory.valid);
 // Real initial Wi-Fi hint is accepted before association and refreshed via
 // existing serialized command lane; subsequent associated Wi-Fi hints ignored.
 s.regulatory(reply,sizeof reply,notification);uint8_t hint[4]={'B','G',5,0};
 s.associated=false;s.regulatory(hint,sizeof hint,0);assert(!s.scanRegulatory.valid && s.regulatoryHint.valid);
 s.associated=true;s.nvm[24]=110;s.commands.response.assign(reply,reply+sizeof reply);
 s.refreshRegulatory();assert(s.scanRegulatory.valid && s.regulatoryRefreshes==1 && s.commands.calls==1);
 assert(s.commands.last[0]=='B' && s.commands.last[1]=='G' && s.commands.last[2]==5);
 for(unsigned i=3;i<28;++i)assert(!s.commands.last[i]);
 auto epoch=s.regulatoryEpoch;s.regulatory(hint,sizeof hint,0);
 assert(s.scanRegulatory.valid && s.regulatoryIgnored==1 && s.regulatoryEpoch==epoch);
 s.refreshRegulatory();assert(s.commands.calls==1);
 hint[2]=2;s.regulatory(hint,sizeof hint,0);s.commands.result=EIO;s.refreshRegulatory();
 assert(!s.scanRegulatory.valid && s.regulatoryRefreshFailures==1 && s.commands.calls==2);
 s.refreshRegulatory();assert(s.commands.calls==2); // no repeated failed query
 s.regulatory(hint,sizeof hint,0);s.commands.result=0;s.commands.hook=[&]{++s.transitionGeneration;};
 s.refreshRegulatory();assert(!s.scanRegulatory.valid && s.regulatoryStale==1);
 s.commands.hook=nullptr;s.regulatory(nullptr,0,0);s.refreshRegulatory();
 assert(s.scanRegulatory.valid && s.commands.last[0]=='Z' && s.commands.last[1]=='Z' && s.commands.last[2]==16);
 s.regulatory(hint,sizeof hint,0);s.commands.hook=[&]{hint[0]='S';hint[1]='U';s.regulatory(hint,4,0);};
 s.refreshRegulatory();assert(!s.scanRegulatory.valid && s.regulatoryStale==2);
 s.commands.hook=nullptr;s.commands.response.resize(23);s.refreshRegulatory();assert(s.regulatoryRefreshFailures==2);
 s.regulatory(reply,sizeof reply,8);auto calls=s.commands.calls;s.refreshRegulatory();assert(s.commands.calls==calls);
 puts("Actual regulatory callback/engine notification invalidation and embedded MCC command1/response9 passed");
}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.cpp').write_text(fixture)
 (p/'fw.bin').write_bytes(zlib.decompress(bytes(int(x,16)for x in re.findall(r'0x([0-9a-fA-F]{2})',(r/'itlwm/hal_iwx/be201_native/firmware106.inc').read_text()))))
 subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test'),str(p/'fw.bin')],env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'),check=True)
assert engine.index('callbacks.regulatory(static_cast')<engine.index('callbacks.ready(mac,')
assert 'self->regulatoryHint.reset();self->regulatoryVersion=0;self->regulatoryLarSupported=false;++self->regulatoryEpoch;self->scanActiveChannels=0;self->readyFlag=false;' in s
