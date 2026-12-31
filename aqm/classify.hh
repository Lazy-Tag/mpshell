#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include "link/tick.hh"

namespace svb {
/* Linux IFF_TUN without IFF_NO_PI: four PI bytes precede the IP header.
   Never classify by encrypted payload, ECN, per-packet ID or arrival time. */
struct Traffic {
    unsigned bucket=0, band=1;
};

inline Traffic classify(const std::string &data, unsigned seed)
{
    const auto *p=reinterpret_cast<const unsigned char *>(data.data());
    const size_t n=data.size();
    if (n<24) return {};
    size_t begin, end, ports;
    unsigned proto, tos;
    if (p[2]==8 && !p[3] && (p[4]>>4)==4) {
        ports=4+4*(p[4]&15);
        if (ports<24 || ports>n) return {};
        begin=16; end=24; proto=p[13]; tos=p[5];
        if ((p[10]&0x3f) || p[11]) ports=n;
    } else if (p[2]==0x86 && p[3]==0xdd && n>=44 && (p[4]>>4)==6) {
        begin=12; end=ports=44; proto=p[10]; tos=((p[4]&15)<<4)|(p[5]>>4);
    } else return {};
    uint32_t hash=(2166136261U^seed^proto)*16777619U;
    for (size_t i=begin;i<end;i++) hash=(hash^p[i])*16777619U;
    if ((proto==6 || proto==17) && n-ports>=4)
        for (size_t i=ports;i<ports+4;i++) hash=(hash^p[i])*16777619U;
    /* Legacy TOS classes: low delay, normal, bulk. Ignore ECN bits. */
    return {(hash^(hash>>16))%1024, (tos&16) ? 0U : (tos&8) ? 2U : 1U};
}
}
