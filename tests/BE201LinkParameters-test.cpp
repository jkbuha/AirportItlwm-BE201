#include "itlwm/hal_iwx/BE201NativeBss.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
struct Ac{unsigned ac_ecwmin,ac_ecwmax,ac_aifsn,ac_txoplimit;};
struct IC{Ac ic_edca_ac[4]={{4,10,3,0},{4,10,7,0},{3,4,2,94},{2,3,2,47}};};
struct Node{unsigned ni_htop1=3;};
int main(){
 using namespace be201_airport;
 IC ic;Node n;
 auto p=captureLinkParameters(&ic,&n,true,false,true,0,false);
 assert(p.qos&&p.sourceValid&&p.protection==6&&!p.legacy&&p.qosFlags(true)==3);
 Bss b{{2,1,2,3,4,5},{2,6,7,8,9,10},108,1,100,1,0xff0,0x150,false,true};
 b.parameters=p;be201_mac::iwl_link_config_cmd wire;
 assert(link(wire,b,true,true)&&wire.modify_mask==0x1e&&wire.protection_flags==6);
 assert(wire.ac[1].cw_min==15&&wire.ac[1].cw_max==1023&&wire.ac[1].aifsn==3);
 assert(wire.ac[0].aifsn==7&&wire.ac[0].cw_min==15);
 assert(wire.ac[2].cw_min==7&&wire.ac[2].cw_max==15&&wire.ac[2].edca_txop==3008);
 assert(wire.ac[3].cw_min==3&&wire.ac[3].cw_max==7&&wire.ac[3].edca_txop==1504);
 for(unsigned i=0;i<4;++i)assert(wire.ac[i].fifos_mask==(1U<<i));
 for(unsigned mode=0;mode<4;++mode)for(unsigned width=0;width<2;++width)for(bool ht:{false,true})for(bool erp:{false,true}){
  auto got=LinkParameters::protectionFlags(erp,ht,mode,width);
  unsigned expected=(erp?1:0)|((ht&&(mode==1||mode==3||(mode==2&&width)))?6:0);
  assert(got==expected);
 }
 auto legacy=captureLinkParameters(&ic,&n,true,true,true,1,true);assert(legacy.legacy&&!legacy.protection);
 assert(legacy.qosFlags(false)==2&&legacy.qosFlags(true)==3);
 auto plain=captureLinkParameters(&ic,&n,false,false,false,0,false);assert(plain.qosFlags(false)==0);
 auto q=captureLinkParameters(&ic,&n,true,false,false,0,false);assert(q.qosFlags(false)==1);
 assert(!p.same(legacy)&&p.same(p));
 for(unsigned i=0;i<4;++i){
  IC bad=ic;bad.ic_edca_ac[i].ac_ecwmin=16;
  auto rejected=captureLinkParameters(&bad,&n,true,false,true,0,false);assert(!rejected.sourceValid&&!rejected.qos&&rejected.protection==6);
  for(auto &ac:rejected.ac)assert(ac.valid()&&ac.aifsn==2);
  bad=ic;bad.ic_edca_ac[i].ac_ecwmin=11;assert(!captureLinkParameters(&bad,&n,true,false,true,0,false).sourceValid);
  bad=ic;bad.ic_edca_ac[i].ac_txoplimit=2048;assert(!captureLinkParameters(&bad,&n,true,false,true,0,false).sourceValid);
  bad=ic;bad.ic_edca_ac[i].ac_aifsn=0;assert(!captureLinkParameters(&bad,&n,true,false,true,0,false).sourceValid);
 }
 ic.ic_edca_ac[3]={15,15,15,2047};b.parameters=captureLinkParameters(&ic,&n,true,false,false,0,false);
 assert(link(wire,b,true,true)&&wire.ac[3].cw_max==32767&&wire.ac[3].edca_txop==65504);
 b.parameters.ac[0].ecwmin=32;assert(!link(wire,b,true,true));
 puts("AP WMM wire values, BE/BK mapping, protection modes, legacy comparison and malformed-parameter bounds passed");
}
