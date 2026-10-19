from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
a=s.index('IOReturn ItlBE201::setTransmitTest(');b=s.index('IOReturn ItlBE201::setReceiveBatchLimit(',a);method=s[a:b]
a=s.index('    unsigned transmitWindow() override{');b=s.index('    void transmitted(',a);getter=s[a:b]
fixture=r'''
#include <cassert>
#include <cstdio>
using IOReturn=int;using IOInterruptState=int;struct OSObject{};
constexpr int kIOReturnBadArgument=1,kIOReturnSuccess=0;
bool locked=false;unsigned locks=0;
int IOSimpleLockLockDisableInterrupt(int){assert(!locked);locked=true;++locks;return 0;}
void IOSimpleLockUnlockEnableInterrupt(int,int){assert(locked);locked=false;}
struct Base{virtual unsigned transmitWindow(){return 32;}};
struct Gate{template<class F>int runAction(F f,void*p){return f(nullptr,p,nullptr,nullptr,nullptr);}};
struct State:Base{unsigned txWindow=1;bool htNormalQoS=false;int txLock=1;unsigned published=0;void publish(){assert(!locked);++published;}
'''
fixture+=getter+r'''};
struct ItlBE201{State*state=nullptr;Gate gate;Gate*getMainCommandGate(){return &gate;}int setTransmitTest(unsigned);};
'''+method+r'''
int main(){ItlBE201 hal;assert(hal.setTransmitTest(1)==kIOReturnBadArgument);State s;hal.state=&s;
for(unsigned v:{0U,2U,3U,31U,33U,99U,102U,0xffffffffU})assert(hal.setTransmitTest(v)==kIOReturnBadArgument);
assert(s.published==0);
for(unsigned v:{1U,4U,32U,1U}){assert(hal.setTransmitTest(v)==0);unsigned n=locks;assert(s.transmitWindow()==v&&locks==n+1&&!locked);}
assert(hal.setTransmitTest(101)==0&&s.htNormalQoS&&s.txWindow==1);
assert(hal.setTransmitTest(100)==0&&!s.htNormalQoS&&s.txWindow==1);
puts("PASS real TX control/getter: finite accepted values, invalid/null guards, lock-protected window, independent QoS switch");}
'''
fixture=fixture.replace('#include <cassert>','#include <cassert>\n#include <initializer_list>')
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'t.cpp';p.write_text(fixture);exe=Path(d)/'t'
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',str(p),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
