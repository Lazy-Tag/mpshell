#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include "codel.hh"
#include "pie.hh"
#include "red.hh"
#include "classify.hh"

namespace svb {
inline bool queue_policy(const std::string &q)
{
    return q=="tail" || q=="gentle_red" || q=="red" || q=="delay" || q=="ared" ||
           q=="codel" || q=="pie" || q=="fq_codel" || q=="fq_pie" ||
           q=="fq_nocodel" || q=="sfq" || q=="pfifo_fast";
}

struct Packet {
    std::string data;
    size_t left;
    Tick arrival;
};

struct Flow {
    std::deque<Packet> queue;
    Tick bytes=0;
    int64_t deficit=0;
    Codel codel;
    Pie pie;
};

/* Shared byte cap. Stochastic hash + byte DRR for SFQ. FQ variants use
   new and old lists (RFC 8290) and independent controllers per bucket. */
class Discipline {
    static constexpr int quantum=1504;
    Tick scale;
    bool priority, fair, prefer_new, pie;
    std::map<unsigned,Flow> flows;
    std::deque<unsigned> fresh, active;
    Flow *current=nullptr;
    size_t count=0;

public:
    explicit Discipline(const std::string &kind, Tick ticks_per_ms=1)
        : scale(ticks_per_ms), priority(kind=="pfifo_fast"), fair(kind=="sfq" || kind.rfind("fq_",0)==0),
          prefer_new(fair && kind!="sfq"), pie(kind=="pie" || kind=="fq_pie") {}

    bool empty() const { return !count; }
    bool eligible(Tick slot) const
    {
        if (!count) return false;
        if (current) return true;
        for (const auto &entry:flows)
            if (!entry.second.queue.empty() && entry.second.queue.front().arrival<=slot)
                return true;
        return false;
    }
    bool classify_packets() const { return priority || fair; }

    Flow &get(Traffic key)
    {
        return flows[priority ? key.band : fair ? key.bucket : 0];
    }

    /* One-packet overlimit variant. Reclaim only from a strictly larger
       competing bucket. Never empty it or touch bytes already in service. */
    std::string reclaim(const Flow &incoming, Tick size, Tick needed, Tick now, Tick target)
    {
        Flow *victim=nullptr;
        size_t offset=0;
        if (!fair) return {};
        for (auto &entry:flows) {
            auto &f=entry.second;
            if (f.queue.size()<2 || f.bytes<=incoming.bytes+size ||
                (victim && victim->bytes>=f.bytes)) continue;
            size_t index=(&f==current) ? 1 : 0;
            if (f.queue[index].data.size()<needed) continue;
            victim=&f;
            offset=index;
        }
        if (!victim) return {};
        if (pie) victim->pie.update(now,victim->queue.front().arrival,target);
        auto it=victim->queue.begin()+offset;
        auto data=std::move(it->data);
        victim->queue.erase(it);
        victim->bytes-=data.size();
        --count;
        return data;
    }

    void push(Flow &f, Traffic key, const std::string &data, Tick now)
    {
        if (fair && f.queue.empty()) {
            f.deficit=quantum;
            (prefer_new ? fresh : active).push_back(key.bucket);
        }
        f.queue.push_back({data,data.size(),now});
        f.bytes+=data.size();
        ++count;
    }

    Flow *select(Tick slot)
    {
        if (current) return current;
        if (!count) return nullptr;
        if (!fair) {
            for (auto &entry:flows)
                if (!entry.second.queue.empty() && entry.second.queue.front().arrival<=slot)
                    return current=&entry.second;
            return nullptr;
        }
        /* A late ferry can still have old slots. Skip future arrivals
           without charging them a quantum or preempting a split packet. */
        for (;;) {
            bool refill=false;
            for (auto *list : {&fresh,&active}) {
                for (size_t i=list->size();i;i--) {
                    unsigned id=list->front();
                    auto &f=flows.at(id);
                    if (f.queue.front().arrival>slot) {
                        list->pop_front();
                        list->push_back(id);
                    } else if (f.deficit<=0) {
                        f.deficit+=quantum;
                        list->pop_front();
                        active.push_back(id);
                        refill=true;
                    } else {
                        return current=&f;
                    }
                }
            }
            if (!refill) return nullptr;
        }
    }

    void pop(Flow &f, bool sent, Tick slot, Tick target)
    {
        auto &p=f.queue.front();
        if (pie) f.pie.update(slot/scale,p.arrival/scale,target);
        if (sent && fair) f.deficit-=int64_t(p.data.size());
        f.bytes-=p.data.size();
        f.queue.pop_front();
        --count;
        current=nullptr;
        if (!f.queue.empty()) return;
        if (fair) {
            auto &list=(!fresh.empty() && &flows.at(fresh.front())==&f) ? fresh : active;
            list.pop_front();
        }
        f.codel.empty();
        f.pie=Pie{};
    }
};
}
