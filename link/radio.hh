#pragma once

#include <new>
#include <sys/mman.h>
#include "clock.hh"
#include "duplex.hh"
#include "wifi/dcf.hh"
#include "timestamp.hh"

namespace svb {
struct Radio {
    Medium path[2];
    Contention contention[2];
    std::atomic<Tick> interval[2] = {{0},{0}};
};
inline Radio *radio = nullptr;
inline const char *profiles[2] = {};

inline void initialize(const char *cell, const char *wifi)
{
    void *p = mmap(nullptr, sizeof(Radio), PROT_READ | PROT_WRITE,
                   MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED)
        throw Exception("shared link clock");
    radio = new(p) Radio{};
    profiles[0] = cell;
    profiles[1] = wifi;
    epoch = timestamp();
}
}
