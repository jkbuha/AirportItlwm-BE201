"""Actual SCAN-completion method, including stale/failure/cancellation controls."""
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text();a=s.index('    void completeWCLMacRestart(');method=s[a:s.index('    static void runTransition(',a)]
a=s.index('    static void runTransition(');dispatcher=s[a:s.index('\n    void resumeOutput()',a)]
assert dispatcher.index('self->transitioning=false;')<dispatcher.index('self->completeWCLMacRestart(')
code=r'''
#include <cassert>
#include <cstdint>
#include <cerrno>
#include <cstdio>
#define AIRPORT_WCL 1
#define __MAC_26_0 260000
#define __IO80211_TARGET 260000
using ieee80211_state=int;
constexpr int IEEE80211_S_SCAN=1,IEEE80211_S_AUTH=2,IFF_RUNNING=0x40;
constexpr int IEEE80211_EVT_DRIVER_STOPPED=1,IEEE80211_EVT_DRIVER_READY=2;
struct IC{bool ic_wcl_mac_reconfig=false;int ic_state=0;struct{unsigned if_flags=0;}ic_if;void(*ic_event_handler)(IC*,int,void*)=event;unsigned ready=0,stopped=0;static void event(IC*p,int code,void*){if(code==2){++p->ready;p->ic_wcl_mac_reconfig=false;}else ++p->stopped;}};
struct State{IC controller;bool readyFlag=false,closing=false;uint64_t transitionGeneration=3;IC*ic(){return &controller;}
METHOD
};
int main(){unsigned cases=0;
for(unsigned bits=0;bits<1024;++bits)for(int error:{0,EIO,ECANCELED}){
 State s;s.controller.ic_wcl_mac_reconfig=bits&1;s.readyFlag=bits&2;s.closing=bits&4;
 bool transitioned=bits&8;s.controller.ic_state=(bits&16)?IEEE80211_S_SCAN:IEEE80211_S_AUTH;
 s.controller.ic_if.if_flags=(bits&32)?IFF_RUNNING:0;
 int next=(bits&64)?IEEE80211_S_SCAN:IEEE80211_S_AUTH;uint64_t gen=(bits&128)?3:2;
 if(bits&256)s.controller.ic_event_handler=nullptr;
 const bool originalPending=s.controller.ic_wcl_mac_reconfig;
 const bool eligible=originalPending&&transitioned&&next==IEEE80211_S_SCAN&&gen==3&&error!=ECANCELED&&s.controller.ic_event_handler;
 const bool success=eligible&&!error&&s.readyFlag&&!s.closing&&s.controller.ic_state==IEEE80211_S_SCAN&&(s.controller.ic_if.if_flags&IFF_RUNNING);
 s.completeWCLMacRestart(error,gen,next,transitioned);
 assert(s.controller.ready==unsigned(success));assert(s.controller.stopped==unsigned(eligible&&!success));
 assert(s.controller.ic_wcl_mac_reconfig==(eligible?false:originalPending));++cases;
}
printf("PASS %u actual MAC completion states: genuine SCAN readiness, failures, stale generations, cancellation, absent handler\\n",cases);
}
'''.replace('METHOD',method).replace('#include <cstdio>','#include <cstdio>\n#include <initializer_list>')
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True);subprocess.run([str(p/'test')],check=True)
