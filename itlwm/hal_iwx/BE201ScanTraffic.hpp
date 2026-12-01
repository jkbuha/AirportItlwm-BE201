// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include <stdint.h>
namespace be201_airport {
// Sample under the command gate. Only recent bulk traffic extends a healthy
// cache's lifetime; genuine roaming and weak-link scans bypass this policy.
struct ScanTraffic {
    uint64_t sampledNs=0,bytes=0,busyNs=0;
    unsigned frames=0;
    void sample(uint64_t now,uint64_t received,unsigned transmitted){
        if(sampledNs && now>sampledNs && now-sampledNs<=2000000000ULL &&
           ((received>=bytes && received-bytes>=131072) ||
            (transmitted>=frames && transmitted-frames>=128)))busyNs=now;
        sampledNs=now;bytes=received;frames=transmitted;
    }
    bool busy(uint64_t now)const{
        return busyNs && now>=busyNs && now-busyNs<2000000000ULL;
    }
};
}
