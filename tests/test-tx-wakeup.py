#!/usr/bin/env python3
"""Exercise the actual native completion restart method with a stopped output thread."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
s=(root/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
a=s.index('    void resumeOutput(){');b=s.index('    void drain(){',a)
method=s[a:b]
fixture=r'''#include <cassert>
#include <cstdio>
#define __PRIVATE_SPI__ 1
constexpr unsigned IFF_RUNNING=1;
struct Queue{bool active=false;};
void ifq_clr_oactive(Queue*q){q->active=false;}
bool ifq_is_oactive(Queue*q){return q->active;}
struct Interface{unsigned wakes=0;void signalOutputThread(){++wakes;}};
struct Ifnet{Queue if_snd;unsigned if_flags=IFF_RUNNING;Interface*iface=nullptr;};
struct IC{struct {Ifnet ac_if;}ic_ac;};
struct State{IC value;bool fill=false;unsigned drains=0;IC*ic(){return &value;}
void drain(){++drains;if(fill)value.ic_ac.ac_if.if_snd.active=true;}
'''
main=r''' };
int main(){State s;Interface iface;auto &ifp=s.value.ic_ac.ac_if;ifp.iface=&iface;
// Previously blocked producer must be awakened once drain leaves capacity.
ifp.if_snd.active=true;s.resumeOutput();assert(!ifp.if_snd.active&&iface.wakes==1&&s.drains==1);
// Draining may fill the native queue again: do not wake until it has room.
s.fill=true;s.resumeOutput();assert(ifp.if_snd.active&&iface.wakes==1);
s.fill=false;s.resumeOutput();assert(!ifp.if_snd.active&&iface.wakes==2);
// Stopped and unpublished interfaces must not receive output work.
ifp.if_flags=0;s.resumeOutput();assert(iface.wakes==2);
ifp.if_flags=IFF_RUNNING;ifp.iface=nullptr;s.resumeOutput();assert(iface.wakes==2);
puts("PASS actual native output restart: wake after capacity returns; no wake while full/stopped/unpublished");}
'''
with tempfile.TemporaryDirectory() as folder:
 p=Path(folder)/'test.cpp';p.write_text(fixture+method+main);exe=Path(folder)/'test'
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
