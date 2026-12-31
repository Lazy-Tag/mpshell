#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <random>

namespace svb {

/* Two ferry processes contend for one 1504-byte opportunity per service interval.
   The first observer commits an immutable outcome for both processes.
   Low bits encode the idle microseconds and the attempting sides. */
struct Contention {
    using Word = uint64_t;
    static constexpr Word history = 4096;
    static constexpr unsigned shift = 28;
    std::atomic<Word> offer[2]{};
    std::atomic<Word> decisions[history]{};

    Contention()
    {
        for (auto &x : offer) std::atomic_init(&x, Word(0));
        for (auto &x : decisions) std::atomic_init(&x, Word(0));
    }

    static Word key(Word ms) { return (ms + 1) << shift; }

    void announce(unsigned side, Word ms, unsigned remaining)
    {
        offer[side].store(key(ms) | remaining);
    }

    enum class Result { wait, freeze, collision, grant, stale };

    Result decide(unsigned side, Word ms, unsigned budget, unsigned &remaining)
    {
        const Word base = key(ms);
        auto &record = decisions[ms % history];
        Word value = record.load();
        while (value < base) {
            Word peer = offer[1-side].load();
            unsigned other = peer >> shift == ms + 1 ? unsigned(peer - base) : UINT32_MAX;
            unsigned first = std::min(remaining, other);
            unsigned mask = 0;
            if (first < budget) {
                if (remaining == first) mask |= 1U << side;
                if (other == first) mask |= 1U << (1-side);
            }
            Word decision = base | (Word(std::min(first, budget)) << 2) | mask;
            if (record.compare_exchange_weak(value, decision)) {
                value = decision;
                break;
            }
        }
        if (value >> shift != ms + 1) return Result::stale;
        unsigned spent = unsigned((value - base) >> 2);
        remaining -= std::min(spent, remaining);
        unsigned mask = value & 3;
        if (!mask) return Result::wait;
        if (mask == 3) return Result::collision;
        return mask & (1U << side) ? Result::grant : Result::freeze;
    }
};

struct DcfConfig {
    unsigned minimum=0, maximum=0, retries=0, slot_us=0, difs_us=0;
};

struct Backoff {
    DcfConfig config;
    unsigned cw, attempts=0, remaining=0;
    std::mt19937 random;

    Backoff(DcfConfig c, unsigned seed)
        : config(c), cw(c.minimum), random(seed ^ 0xd1b54a35U) {}

    /* CW+1 is a power of two. Use a separate stream from loss and AQM. */
    void draw()
    {
        remaining = config.difs_us + (random() & cw)*config.slot_us;
    }
    void freeze()
    {
        const unsigned slot=config.slot_us;
        remaining=config.difs_us+std::min(cw,(remaining+slot-1)/slot)*slot;
    }
    void reset() { cw=config.minimum; attempts=0; }

    bool retry()
    {
        if (attempts >= config.retries) return false;
        ++attempts;
        cw = std::min(config.maximum, 2*cw+1);
        draw();
        return true;
    }
};
}
