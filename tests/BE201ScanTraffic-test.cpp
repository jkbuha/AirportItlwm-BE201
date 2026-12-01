#include <cassert>
#include <cstdio>
#include "itlwm/hal_iwx/BE201ScanTraffic.hpp"
int main(){
    be201_airport::ScanTraffic s;
    constexpr uint64_t second=1000000000ULL;
    assert(!s.busy(second));
    s.sample(second,99999999,99999);assert(!s.busy(second)); // no initial cumulative-count spike
    s.sample(2*second,99999999+131071,99999);assert(!s.busy(2*second));
    s.sample(3*second,99999999+262143,99999);assert(s.busy(3*second));
    assert(s.busy(5*second-1)&&!s.busy(5*second)&&!s.busy(2*second));
    s.sample(6*second,999999999,999999);assert(!s.busy(6*second)); // stale interval
    s.sample(7*second,0,0);assert(!s.busy(7*second)); // reset/wrap does not look busy
    s.sample(8*second,0,128);assert(s.busy(8*second));
    s.sample(8*second,999999,256);assert(s.busy(8*second)); // repeated clock cannot infer rate
    s.sample(10*second,999999,256);assert(!s.busy(10*second));
    puts("Scan traffic: RX/TX thresholds, initial sample, idle expiry, stale interval and counter reset passed");
}
