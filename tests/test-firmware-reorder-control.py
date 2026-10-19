from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
a=s.index('    void applyFirmwareReorder(');b=s.index('    void clearRxBA(',a);apply=s[a:b]
a=s.index('IOReturn ItlBE201::setFirmwareReorder(');b=s.index('IOReturn ItlBE201::setTransmitTest(',a);setter=s[a:b]
test=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
using IOReturn=int;struct OSObject{};
constexpr int kIOReturnNotReady=1,kIOReturnBusy=2,kIOReturnSuccess=0,IEEE80211_BA_AGREED=2,IEEE80211_BA_GAP_TIMEOUT=300;
struct Timer{bool pending=true;};void timeout_del(Timer*p){p->pending=false;}
void timeout_add_msec(Timer*p,int n){assert(n==300);p->pending=true;}
struct BA{bool ba_firmware_reorder=false;int ba_state=2;void*ba_buf=(void*)1;unsigned ba_gapwait=1;Timer ba_gap_to;};
struct Node{BA ni_rx_ba[16];};struct IC{Node*ic_bss;};
uint64_t now=100;void clock_get_uptime(uint64_t*p){*p=now;}void absolutetime_to_nanoseconds(uint64_t n,uint64_t*p){*p=n;}
struct Gate{template<class F>int runAction(F f,void*a){return f(nullptr,a,nullptr,nullptr,nullptr);}};
struct State{
 bool readyFlag=true,closing=false,associated=true,authorized=true,transitioning=false,scanning=false,pendingTransition=false,width40Enabled=false,rxBAEnabled=true,firmwareReorder=false;
 uint64_t reorderTrialDeadline=0;unsigned rxBAIds[16]{1};Node node;IC local{&node};IC*ic(){return &local;}void publish(){}
'''+apply+r'''
};
struct ItlBE201{using State=::State;State*state=nullptr;Gate gate;Gate*getMainCommandGate(){return &gate;}IOReturn setFirmwareReorder(bool);};
'''+setter+r'''
int main(){
 State s;ItlBE201 h;assert(h.setFirmwareReorder(true)==kIOReturnNotReady);h.state=&s;
 assert(!s.firmwareReorder);
 for(bool*busy:{&s.scanning,&s.transitioning,&s.pendingTransition,&s.width40Enabled}){
  *busy=true;assert(h.setFirmwareReorder(true)==kIOReturnBusy&&!s.firmwareReorder);*busy=false;
 }
 s.authorized=false;assert(h.setFirmwareReorder(true)==kIOReturnBusy);s.authorized=true;
 assert(h.setFirmwareReorder(true)==0&&s.firmwareReorder&&s.reorderTrialDeadline==now+60000000000ULL);
 assert(s.node.ni_rx_ba[0].ba_firmware_reorder&&!s.node.ni_rx_ba[0].ba_gap_to.pending);
 assert(!s.node.ni_rx_ba[1].ba_firmware_reorder); // unmapped BA unaffected
 // Restoration must work even while scanning and restore the pending-hole timer.
 s.scanning=true;assert(h.setFirmwareReorder(false)==0&&!s.firmwareReorder&&!s.reorderTrialDeadline);
 assert(!s.node.ni_rx_ba[0].ba_firmware_reorder&&s.node.ni_rx_ba[0].ba_gap_to.pending);
 s.node.ni_rx_ba[0].ba_gapwait=0;s.scanning=false;
 assert(h.setFirmwareReorder(true)==0);assert(h.setFirmwareReorder(false)==0&&!s.node.ni_rx_ba[0].ba_gap_to.pending);
 s.local.ic_bss=nullptr;assert(h.setFirmwareReorder(false)==0);
 puts("PASS actual firmware reorder control: default-off, guards, cancellation for mapped BA only, 60s deadline, busy-state restoration and pending-hole rearm");
}
'''
test=test.replace('#include <cstdio>','#include <cstdio>\n#include <initializer_list>')
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(test)
 subprocess.run(['c++','-std=c++17','-I'+str(r),'-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
