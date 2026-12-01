#include "itlwm/hal_iwx/BE201LegacyRate.hpp"
#include <cassert>
#include <cstdio>
int main(){unsigned checks=0;const unsigned c[]={2,4,11,22},o[]={12,18,24,36,48,72,96,108};
for(unsigned flags=0;flags<65536;++flags){unsigned expected=0,f=(flags>>8)&7,i=flags&7;
 if(!(flags&0xf8)){if(f==0&&i<4)expected=c[i];if(f==1)expected=o[i];}
 assert(be201LegacyRateHalfMbps(flags)==expected);++checks;}
assert(be201LegacyRateHalfMbps(0x4107)==108);
printf("PASS firmware legacy TX-rate decode: %u encodings, including observed 54Mbps\n",checks);}
