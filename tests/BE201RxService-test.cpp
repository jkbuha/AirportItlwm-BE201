#include "itlwm/hal_iwx/BE201RxService.hpp"
#include <cassert>
#include <cstdio>
int main(){
 BE201RxService s;
 for(unsigned i=0;i<10000;++i){assert(s.shouldYield(false,true));assert(s.shouldYield(true,false));}
 for(unsigned i=0;i<10000;++i){for(unsigned n=0;n<4;++n)assert(!s.shouldYield(true,true));assert(s.shouldYield(true,true));}
 assert(!s.shouldYield(true,true));assert(s.shouldYield(true,false));
 for(unsigned n=0;n<4;++n)assert(!s.shouldYield(true,true));assert(s.shouldYield(false,true));
 for(unsigned n=0;n<4;++n)assert(!s.shouldYield(true,true));assert(s.shouldYield(true,true));
 puts("PASS production RX scheduler: queued-work catch-up, mandatory yield every fifth backlogged pass, idle/init always sleep and reset burst budget");
}
