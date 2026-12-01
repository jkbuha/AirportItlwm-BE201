// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include <stdint.h>
#include <string.h>
namespace be201 {
// Linux fw/api/power.h CLIENT_PM_POWER_TABLE_S_VER_3 (MAC_PM_POWER_TABLE).
struct __attribute__((packed)) MacPowerConfigV3 {
 uint32_t idAndColor;uint16_t flags,keepAliveSeconds;
 uint32_t rxDataTimeout,txDataTimeout;
 uint8_t lprxThreshold,skipDtimPeriods,qndpTid,uapsdAcFlags;
};
static_assert(sizeof(MacPowerConfigV3)==20,"MAC_PM_POWER_TABLE API v3");
inline bool macPowerCam(MacPowerConfigV3 &out,unsigned beaconTU,unsigned dtim){
 memset(&out,0,sizeof(out));if(!beaconTU || beaconTU>65535 || dtim>255)return false;
 // Linux requires this even in CAM. Zero DTIM uses the existing Iwx fallback1.
 uint64_t us=uint64_t(3)*beaconTU*(dtim?dtim:1)*1024;
 unsigned seconds=unsigned((us+999999)/1000000);if(seconds<25)seconds=25;
 if(seconds>65535)return false;
 auto p=reinterpret_cast<uint8_t*>(&out.keepAliveSeconds);p[0]=uint8_t(seconds);p[1]=uint8_t(seconds>>8);
 // MAC0/color0; flags0 keeps RF/PM/SMPS/UAPSD/DTIM skipping disabled.
 return true;
}
}
