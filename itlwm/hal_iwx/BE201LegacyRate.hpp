// SPDX-License-Identifier: GPL-2.0
#pragma once
// Linux iwlwifi fw/api/rs.h rate_n_flags v2/v3 legacy formats.
inline unsigned be201LegacyRateHalfMbps(unsigned rate) {
    unsigned format=(rate>>8)&7,index=rate&7;
    if(rate&0xf8)return 0; // reserved low-byte bits in legacy format
    const unsigned cck[]={2,4,11,22};
    const unsigned ofdm[]={12,18,24,36,48,72,96,108};
    if(format==0 && index<4)return cck[index];
    if(format==1)return ofdm[index];
    return 0;
}
