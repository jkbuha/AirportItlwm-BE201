"""Actual State callback, actual engine invalidation dispatch and embedded ABI."""
from pathlib import Path
import os,re,subprocess,tempfile,zlib
r=Path(__file__).resolve().parents[1]
s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
method=s[s.index('    void regulatory('):s.index('    struct Ready {')]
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
using IOReturn=int;constexpr int kIOReturnSuccess=0;struct OSObject{};
struct BE201Log{template<class...A>static void append(const char*,A...){}};
struct Gate{template<class F>int runAction(F f,void*a){return f(nullptr,a,nullptr,nullptr,nullptr);}};
struct Base{virtual void regulatory(const uint8_t*,unsigned,unsigned){}};
struct State:Base{
 be201::ScanRegulatory scanRegulatory;unsigned regulatoryEvents=0,published=0;
 Gate g;Gate*gate(){return &g;}void publish(){++published;}void publishLog(){}
'''+method+r'''
};
unsigned mccLength=999;
void receive(bool booted,const uint8_t *packet,Base &callbacks){
'''+dispatch+r'''
}
int main(int argc,char**argv){
 assert(argc==2);std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t>image{std::istreambuf_iterator<char>(f),{}};
 unsigned command=0,notification=0;
 assert(be201::firmwareCommandVersion({image.data(),image.size()},0xc8,1,command)&&command==1);
 assert(be201::firmwareCommandVersion({image.data(),image.size()},0xc8,1,notification,true)&&notification==9);
 uint8_t reply[24+110*4]{};reply[4]='B';reply[5]='G';reply[16]=16;reply[20]=110;
 State s;s.regulatory(reply,sizeof reply,notification);assert(s.scanRegulatory.valid&&s.regulatoryEvents==1&&s.published==1);
 uint8_t packet[8]{};packet[4]=0xc9;packet[5]=1;
 receive(false,packet,s);assert(s.scanRegulatory.valid && !mccLength);
 packet[5]=2;receive(true,packet,s);assert(s.scanRegulatory.valid);
 packet[5]=1;receive(true,packet,s);assert(!s.scanRegulatory.valid&&s.regulatoryEvents==2);
 s.regulatory(reply,sizeof reply,notification);assert(s.scanRegulatory.valid);
 packet[5]=0;receive(true,packet,s);assert(!s.scanRegulatory.valid);
 s.regulatory(reply,sizeof reply,notification);
 s.regulatory(reply,sizeof reply-1,notification);assert(!s.scanRegulatory.valid);
 s.regulatory(reply,sizeof reply,8);assert(!s.scanRegulatory.valid);
 puts("Actual regulatory callback/engine notification invalidation and embedded MCC command1/response9 passed");
}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.cpp').write_text(fixture)
 (p/'fw.bin').write_bytes(zlib.decompress(bytes(int(x,16)for x in re.findall(r'0x([0-9a-fA-F]{2})',(r/'itlwm/hal_iwx/be201_native/firmware106.inc').read_text()))))
 subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test'),str(p/'fw.bin')],env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'),check=True)
assert engine.index('callbacks.regulatory(static_cast')<engine.index('callbacks.ready(mac,')
assert 'self->scanRegulatory.reset();self->scanActiveChannels=0;self->readyFlag=false;' in s
