#pragma once

#include <atomic>
#include "tick.hh"

namespace svb {
constexpr Tick idle = UINT64_MAX;

/* Each direction runs in its own ferry process. One owner per logical ms.
   Keep the last grant across duplicate opportunities in a single trace. */
struct Medium {
    std::atomic<Tick> ready[2] = {{idle}, {idle}};
    /* Preserve grants across poll jitter. A stale ferry cannot reclaim
       an already reused slot. */
    static constexpr Tick history = 4096;
    std::atomic<Tick> grants[history];
    Medium()
    {
        for (auto &grant : grants)
            std::atomic_init(&grant, Tick(0));
    }
    std::atomic<Tick> last{0};

    bool acquire(unsigned side, Tick ms)
    {
        auto &grant = grants[ms % history];
        Tick old = grant.load();
        const Tick key = (ms + 1) * 2 + side;
        for (;;) {
            if (old / 2 >= ms + 1)
                return old == key;
            if (ready[1 - side].load() == ms && side == last.load())
                return false;
            if (grant.compare_exchange_weak(old, key)) {
                last.store(side);
                return true;
            }
        }
    }
};
static_assert(std::atomic<Tick>::is_always_lock_free, "shared lock-free slots required");
}
