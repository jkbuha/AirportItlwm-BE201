#!/usr/bin/env python3
"""Run the real native newState guard against early attach and restart windows."""
import os,subprocess,tempfile
from pathlib import Path
r=Path(__file__).resolve().parents[1];s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
a=s.index('int ItlBE201::newState(');b=s.index('\nint ItlBE201::setKey(',a)
source=r'''
#include <cassert>
#include <cerrno>
#include <cstdint>
#include <cstdio>
using ieee80211_state=int;constexpr int IEEE80211_S_SCAN=1,IEEE80211_S_RUN=4;
struct ieee80211com{void *ic_softc;};
struct Timer{int calls=0;void setTimeoutMS(int){++calls;}};
struct State{void clearPendingKeys(){}bool readyFlag=false,closing=false,transitioning=false,pendingTransition=false,preparingScan=false,scanning=false;
 int desired=0,desiredArgument=0,executingState=0,executingArgument=0;uint64_t transitionGeneration=0;
 Timer timer;Timer*transitionTimer=&timer;};
struct ItlBE201{State*state;static int newState(ieee80211com*,int,int);};
'''+s[a:b]+r'''
int main(){State s;ItlBE201 h{&s};ieee80211com ic{&h};
 assert(ItlBE201::newState(&ic,1,-1)==ENXIO && !s.pendingTransition); // no early firmware start
 s.transitioning=true;s.executingState=2;
 assert(ItlBE201::newState(&ic,1,-1)==0 && s.pendingTransition && s.desired==1 && s.transitionGeneration==1 && s.timer.calls==1);
 assert(ItlBE201::newState(&ic,1,-1)==0 && s.transitionGeneration==1); // coalesce identical request
 s.closing=true;assert(ItlBE201::newState(&ic,2,0)==ENXIO);
 puts("PASS actual association queue: reject early attach; preserve AP request during restart; coalesce; reject teardown");}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(source)
 subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-g','-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'),check=True)
