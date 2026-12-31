#pragma once

#include <algorithm>
#include <random>
#include <string>
#include "link/tick.hh"

namespace svb {
struct Red {
    double average = 0;
    bool drop(const std::string &policy, Tick used, Tick free_limit, std::mt19937 &rng)
    {
        if (policy != "red" && policy != "gentle_red")
            return false;
        /* Byte RED variant, EWMA weight 1/8, reset after idle. */
        average += (double(used) - average) / 8;
        const double fraction = average / free_limit;
        if (policy=="gentle_red") {
            /* Gentle RED with thresholds at 20% and 50% of usable bytes. */
            if (fraction<=.2) return false;
            const double probability=fraction<.5 ? .1*(fraction-.2)/.3
                                                  : .1+.9*(fraction-.5)/.5;
            return rng()/4294967296.0 < probability;
        }
        if (fraction >= 0.8)
            return true;
        return fraction > 0.2 &&
            rng() / 4294967296.0 < 0.1 * (fraction - 0.2) / 0.6;
    }
};

/* Byte ARED: normalize by the current usable capacity, adapt max_p
   every 500 ms with additive increase and multiplicative decrease. */
struct AdaptiveRed {
    double average=0, maximum=.1;
    Tick next=0;
    void adapt(Tick now)
    {
        if (!next) next=now+500;
        while (next<=now) {
            if (average>.56)
                maximum=std::min(.5,maximum+std::min(.01,maximum/4));
            if (average<.44)
                maximum=std::max(.01,maximum*.9);
            next+=500;
        }
    }
    bool drop(Tick now, Tick bytes, Tick capacity, double sample)
    {
        adapt(now);
        average+=(double(bytes)/capacity-average)/8;
        return average>=.8 || (average>.2 && sample<maximum*(average-.2)/.6);
    }
};
}
