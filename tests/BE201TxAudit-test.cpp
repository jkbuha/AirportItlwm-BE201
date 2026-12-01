#include "itlwm/hal_iwx/BE201TxAudit.hpp"
#include <cassert>
#include <cstdio>

int main(){
    unsigned cases=0;
    const uint8_t local[6]={2,3,4,5,6,7},peer[6]={8,9,10,11,12,13};
    for(unsigned bits=0;bits<4096;++bits){
        BE201TxAudit a;uint8_t f[64]{};f[0]=8|((bits&1)?128:0);
        f[1]=((bits&2)?64:0)|((bits&4)?1:2);
        memcpy(f+10,local,6);memcpy(f+4,peer,6);
        if(bits&8)++f[10];if(bits&16)++f[4];
        uint8_t bss[6];memcpy(bss,local,6);if(bits&32)++bss[0];
        uint8_t before[64];memcpy(before,f,64);
        assert(a.record(f,64,local,bss,peer,bits&64,bits&128,bits&256,bits&512));
        assert(a.samples==1&&a.sourceLocal==unsigned(!(bits&8)));
        assert(a.sourceBss==unsigned(!memcmp(f+10,bss,6)));
        assert(a.receiverPeer==unsigned(!(bits&16))&&a.localBss==unsigned(!(bits&32)));
        assert(a.toDS==unsigned(bool(bits&4))&&a.qos==unsigned(bool(bits&1)));
        assert(a.protectedFrames==unsigned(bool(bits&2))&&a.installedKey==unsigned(bool(bits&64)));
        assert(a.authorizedFrames==unsigned(bool(bits&128))&&a.nodeQoS==unsigned(bool(bits&256))&&a.ht==unsigned(bool(bits&512)));
        assert(!memcmp(before,f,64));++cases;
    }
    for(unsigned size=0;size<=2305;++size)for(unsigned mode=0;mode<3;++mode){
        uint8_t f[2306]{};f[0]=mode?0x88:8;f[1]=mode==2?128:0;
        BE201TxAudit a;unsigned header=mode==0?24:mode==1?26:30;
        assert(a.record(f,size,local,local,peer,false,false,false,false)==(size>=header&&size<=2304));++cases;
    }
    for(unsigned fc=0;fc<256;++fc){
        uint8_t f[64]{};f[0]=uint8_t(fc);BE201TxAudit a;
        assert(a.record(f,64,local,local,peer,false,false,false,false)==((fc&15)==8));++cases;
    }
    {uint8_t f[64]{};f[0]=8;BE201TxAudit a;
     assert(!a.record(nullptr,64,local,local,peer,0,0,0,0));
     assert(!a.record(f,64,nullptr,local,peer,0,0,0,0));
     assert(!a.record(f,64,local,nullptr,peer,0,0,0,0));
     assert(!a.record(f,64,local,local,nullptr,0,0,0,0));
     for(unsigned i=0;i<1000;++i)assert(a.record(f,64,local,local,peer,1,1,1,1)==(i<64));
     assert(a.samples==64&&a.installedKey==64&&a.authorizedFrames==64);++cases;
    }
    printf("PASS %u TX scalar audit cases: addresses/flags, truncation, no mutation, nulls and strict 64-frame bound\n",cases);
}
