#pragma once
#include <string.h>
// Other AP beacons/probe replies remain available to the scan cache, but must
// not update the associated peer's sequence, RSSI or inactivity bookkeeping.
inline bool be201ForeignScanFrame(const unsigned char *header,unsigned size,const unsigned char peer[6]){
 if(!header||!peer||size<24)return false;
 unsigned subtype=header[0]&0xfc;
 return (subtype==0x80||subtype==0x50)&&!(header[0]&3)&&memcmp(header+16,peer,6)!=0;
}

// Receive bridge accepts management and data frames. For a station, the AP
// must be the transmitter; management frames must also name our BSSID.
inline bool be201ForeignLinkFrame(const unsigned char *header,unsigned size,const unsigned char peer[6]){
 if(!header||!peer||size<24||(header[0]&3))return false;
 unsigned type=header[0]&12;
 if(type!=0&&type!=8)return false;
 return memcmp(header+10,peer,6)!=0 || (type==0&&memcmp(header+16,peer,6)!=0);
}
