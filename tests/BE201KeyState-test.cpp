#include "itlwm/hal_iwx/BE201KeyState.hpp"
#include <cassert>
#include <cstdio>
int main(){
    BE201KeyState state;uint8_t a[16]={1},b[16]={2};uint64_t rx[16]={},tx=0;unsigned checks=0;
    for(unsigned key=0;key<5;++key){
        assert(!state.same(key,a));assert(state.remember(key,a,0,rx));assert(state.same(key,a));
        for(unsigned step=1;step<=1024;++step){
            for(unsigned tid=0;tid<16;++tid)rx[tid]=step+tid;
            state.observe(key,step,rx);tx=0;memset(rx,0,sizeof(rx));state.restore(key,tx,rx);
            assert(tx==step);for(unsigned tid=0;tid<16;++tid)assert(rx[tid]==step+tid);checks+=17;
        }
        assert(!state.same(key,b));memset(rx,0,sizeof(rx));assert(state.remember(key,b,0,rx));
        tx=0;state.restore(key,tx,rx);assert(tx==0 && !rx[0]);state.remove(key);assert(!state.same(key,b));
    }
    assert(!state.remember(5,a,0,rx));assert(!state.remember(0,a,1ULL<<48,rx));
    rx[15]=1ULL<<48;assert(!state.remember(0,a,0,rx));state.reset();
    printf("BE201 same-key PN/replay guard checks passed: %u\n",checks);
}
