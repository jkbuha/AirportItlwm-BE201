from pathlib import Path
import os,subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text();a=s.index('IOReturn ItlBE201::setScanSurvey(');b=s.index('IOReturn ItlBE201::setWidthMode(',a);method=s[a:b]
source=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include "itlwm/hal_iwx/BE201ScanSurvey.hpp"
#include "itlwm/hal_iwx/BE201Channels.hpp"
using IOReturn=int;constexpr int kIOReturnNotReady=1,kIOReturnBusy=2,kIOReturnSuccess=0,kIOReturnBadArgument=3,IEEE80211_F_BGSCAN=1;
struct OSObject{};
uint64_t now=123;void clock_get_uptime(uint64_t*p){*p=now;}void absolutetime_to_nanoseconds(uint64_t x,uint64_t*p){*p=x;}
struct Gate{template<class F>int runAction(F f,void*a){return f(nullptr,a,nullptr,nullptr,nullptr);}};
struct State{bool readyFlag=true,closing=false,associated=true,authorized=true,transitioning=false,scanning=false,pendingTransition=false,width40Enabled=false,pendingBackground=false;unsigned char nvm[488]{};BE201ScanSurvey survey;uint64_t surveyDeadline=0;void publish(){}};
struct Ifnet{State*state;bool allow=true;};struct Ic{unsigned ic_flags=0;struct{Ifnet ac_if;}ic_ac;};
void ieee80211_begin_cache_bgscan(Ifnet*p){if(p->allow)p->state->pendingBackground=true;}
struct ItlBE201{State*state=nullptr;Ic com;Gate gate;Gate*getMainCommandGate(){return &gate;}IOReturn setScanSurvey(unsigned);};
'''+method+r'''
int main(){
 State s;ItlBE201 h;assert(h.setScanSurvey(124)==kIOReturnNotReady);h.state=&s;h.com.ic_ac.ac_if.state=&s;
 s.nvm[7]=1;s.nvm[8]=3;s.nvm[24]=110;s.nvm[28+4*be201_airport::legacyNvmIndex(124)]=1;
 for(unsigned invalid: {1U,14U,181U,256U,511U,512U,0xffffffffU})assert(h.setScanSurvey(invalid)==kIOReturnBadArgument);
 s.scanning=true;assert(h.setScanSurvey(124)==kIOReturnBusy&&!s.survey.enabled);s.scanning=false;
 s.width40Enabled=true;assert(h.setScanSurvey(124)==kIOReturnBusy);s.width40Enabled=false;
 assert(h.setScanSurvey(124)==0&&s.survey.enabled&&s.survey.channel==124&&!s.survey.longDwell&&s.pendingBackground&&s.surveyDeadline==now+30000000000ULL);
 s.scanning=true;assert(h.setScanSurvey(0)==0&&!s.survey.enabled&&!s.surveyDeadline&&!s.survey.channel);s.scanning=false;s.pendingBackground=false;
 assert(h.setScanSurvey(380)==0&&s.survey.longDwell&&s.survey.channel==124);assert(h.setScanSurvey(0)==0);s.pendingBackground=false;
 assert(h.setScanSurvey(255)==0&&s.survey.enabled&&!s.survey.channel&&!s.survey.longDwell);assert(h.setScanSurvey(0)==0);s.pendingBackground=false;
 h.com.ic_ac.ac_if.allow=false;assert(h.setScanSurvey(124)==kIOReturnBusy&&!s.survey.enabled&&!s.surveyDeadline);
 puts("PASS actual survey control: NVM/value validation, busy guards, forced passive cache scan, 30s deadline, immediate stop and rejected-start cleanup");
}
'''
source=source.replace('#include <cstdio>','#include <cstdio>\n#include <initializer_list>')
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(source)
 subprocess.run(['c++','-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
