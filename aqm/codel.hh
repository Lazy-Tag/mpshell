#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include "link/tick.hh"

namespace svb {
/* CoDel, RFC 8289. Millisecond control clock. Only a new, unserved
   packet is eligible. The residual backlog excludes that packet. */
struct Codel {
    static constexpr Tick interval=100;
    Tick above=0, next=0, count=0, previous=0;
    bool dropping=false;

    bool drop(Tick now, Tick sojourn, Tick remaining, Tick target)
    {
        if (sojourn<target || remaining<=1504) {
            above=0;
            dropping=false;
            return false;
        }
        if (!above) {
            above=now+interval;
            return false;
        }
        if (now<above) return false;
        if (!dropping) {
            Tick delta=count-previous;
            count=(delta>1 && now<next+16*interval) ? delta : 1;
            previous=count;
            next=now;
            dropping=true;
        } else {
            if (now<next) return false;
            ++count;
        }
        next+=std::max<Tick>(1,Tick(interval/std::sqrt(double(count))));
        return true;
    }

    void empty() { above=0; dropping=false; }
};
}
