#include "itlwm/hal_iwx/BE201RxView.hpp"
#include <cstdio>
#include <cstring>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"RX adapter check failed line%d\n",__LINE__);return 1;}}while(0)
int main(){unsigned char rx[256]={};BE201RxView v{};
 CHECK(!BE201RxView::parse(nullptr,256,v));CHECK(!BE201RxView::parse(rx,87,v));rx[0]=40;rx[12]=3;rx[64]=0x80;rx[2]=0x20;
 CHECK(BE201RxView::parse(rx,104,v)&&v.headerBytes==24&&v.bodyBytes==12&&v.header==rx+64&&v.body==rx+88&&!v.hardwareCcmp);CHECK(!BE201RxView::parse(rx,103,v));
 rx[64]=0x88;rx[65]=0x42;rx[0]=54;rx[3]=0x20;rx[12]=0x43;rx[13]=2;
 CHECK(BE201RxView::parse(rx,118,v)&&v.headerBytes==26&&v.bodyBytes==22&&v.body==rx+92&&v.hardwareCcmp);
 rx[12]=3;CHECK(!BE201RxView::parse(rx,118,v));rx[12]=0xc3;CHECK(!BE201RxView::parse(rx,118,v));rx[12]=0x43;rx[13]=1;CHECK(!BE201RxView::parse(rx,118,v));rx[13]=2;
 rx[0]=39;CHECK(!BE201RxView::parse(rx,103,v));rx[0]=40;CHECK(BE201RxView::parse(rx,104,v)&&v.bodyBytes==8);rx[0]=54;
 rx[65]=0xc3;CHECK(BE201RxView::parse(rx,118,v)&&v.headerBytes==36&&v.body==rx+102&&v.bodyBytes==12);rx[65]=0x42;
 rx[64]=0xb0;CHECK(!BE201RxView::parse(rx,118,v));rx[64]=0x84;CHECK(!BE201RxView::parse(rx,118,v));rx[64]=0x89;CHECK(!BE201RxView::parse(rx,118,v));
 rx[64]=0x88;rx[0]=192;CHECK(BE201RxView::parse(rx,256,v));rx[0]=193;CHECK(!BE201RxView::parse(rx,256,v));
 for(unsigned n=0;n<65536;++n){rx[0]=static_cast<unsigned char>(n);rx[1]=static_cast<unsigned char>(n>>8);if(BE201RxView::parse(rx,sizeof(rx),v)){CHECK(v.headerBytes+v.bodyBytes<=n&&v.body+v.bodyBytes<=rx+sizeof(rx));}}
 std::printf("PASS %u adapter bounds/CCMP/padding/FCS checks (all 65536 length fields)\n",checks);
}
