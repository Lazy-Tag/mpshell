#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include "link/tick.hh"

namespace svb {
/* RFC 8033 style time-based PIE with head-of-line delay samples. A
   constant head lets us lazily catch up ticks without wall-clock timers. */
struct Pie {
    Tick next=0, old=0, burst_end=0;
    double probability=0;

    void update(Tick now, Tick head, Tick target)
    {
        if (!next) {
            next=head+15;
            burst_end=head+150;
        }
        while (next<=now) {
            Tick delay=next>head ? next-head : 0;
            double scale=probability<1e-6 ? 2048 : probability<1e-5 ? 512 :
                         probability<1e-4 ? 128 : probability<1e-3 ? 32 :
                         probability<.01 ? 8 : probability<.1 ? 2 : 1;
            double change=(.125*(double(delay)-target)+1.25*(double(delay)-old))/1000;
            if (!delay && !old) probability*=.98;
            probability=std::clamp(probability+change/scale,0.,1.);
            if (!probability && delay<target/2. && old<target/2.)
                burst_end=next+150;
            old=delay;
            next+=15;
        }
    }

    bool drop(Tick now, Tick bytes, Tick target, double sample) const
    {
        return bytes>=3008 && now>=burst_end && (old>=target/2. || probability>=.2)
               && sample<probability;
    }
};
}
