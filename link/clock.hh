#pragma once

#include <ctime>
#include "tick.hh"
#include "exception.hh"

namespace svb {
inline Tick epoch = 0;
inline Tick monotonic_us()
{
    timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC,&ts)) throw Exception("monotonic clock");
    return Tick(ts.tv_sec)*1000000 + ts.tv_nsec/1000;
}
inline Tick (*clock_us)() = monotonic_us;
}
