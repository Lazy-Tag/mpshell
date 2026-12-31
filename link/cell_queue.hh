#pragma once

#include <algorithm>
#include <atomic>
#include <climits>
#include <ctime>
#include <deque>
#include <fstream>
#include <limits>
#include <new>
#include <random>
#include <sstream>
#include <sys/mman.h>
#include <vector>
#include "file_descriptor.hh"
#include "timestamp.hh"
#include "profile.hh"
#include "radio.hh"

void assert_not_root();

class CellQueue {
    using Tick = svb::Tick;
    svb::Medium &medium;
    unsigned side;
    svb::Profile profile;
    svb::Contention &contention;
    svb::Backoff backoff;
    std::mt19937 rng;
    std::vector<Tick> trace;
    svb::Discipline packets;
    svb::AdaptiveRed ared;
    Tick cycle = 0, used = 0, capacity;
    size_t index = 0, change = 0;
    svb::Red red;
    std::ofstream log;

    Tick elapsed() const
    {
        return profile.scale==1 ? timestamp()-svb::epoch : svb::clock_us()-svb::epoch*1000;
    }
    unsigned interval_us() const { return profile.scale==1 ? 1000 : unsigned(trace.front()); }
    Tick round_id(Tick slot) const { return slot / trace.front(); }
    Tick next() const { return cycle + trace[index]; }

    void announce()
    {
        if (profile.dcf.slot_us) {
            if (packets.empty()) contention.offer[side].store(0);
            else contention.announce(side,round_id(next()),backoff.remaining);
        } else if (profile.half)
            medium.ready[side].store(packets.empty() ? svb::idle : next());
    }

    void event(Tick t, const char *reason, size_t bytes,
               const std::string *data = nullptr)
    {
        if (observer)
            observer(t, reason, bytes, used, data);
        if (log.is_open())
            log << "# svb " << t << ' ' << reason << ' ' << bytes
                << ' ' << used << ' ' << elapsed() << std::endl;
    }

    void expire(Tick slot)
    {
        while (auto *f=packets.select(slot)) {
            auto &p=f->queue.front();
            if (p.left!=p.data.size()) break;
            if (profile.aqm=="delay") {
                if ((slot-p.arrival)/profile.scale<profile.target) break;
            } else if (profile.aqm=="codel" || profile.aqm=="fq_codel") {
                if (!f->codel.drop(slot/profile.scale,(slot-p.arrival)/profile.scale,f->bytes-p.data.size(),profile.target))
                    break;
            } else break;
            used-=p.data.size();
            event(slot,profile.aqm.c_str(),p.data.size(),&p.data);
            packets.pop(*f,false,slot,profile.target);
        }
    }

    bool access(Tick slot)
    {
        if (!profile.dcf.slot_us) return !profile.half || medium.acquire(side,slot);
        using Result = svb::Contention::Result;
        event(slot,"dcf_backoff",backoff.remaining);
        auto result=contention.decide(side,round_id(slot),interval_us(),backoff.remaining);
        switch (result) {
        case Result::grant:
            event(slot,"dcf_grant",backoff.cw);
            return true;
        case Result::collision:
            event(slot,"dcf_collision",backoff.cw);
            if (backoff.retry()) {
                event(slot,"dcf_retry",backoff.cw);
            } else {
                auto *f=packets.select(slot);
                auto &data=f->queue.front().data;
                used-=data.size();
                event(slot,"retry_drop",data.size(),&data);
                packets.pop(*f,false,slot,profile.target);
                backoff.reset();
                if (!packets.empty()) backoff.draw();
            }
            break;
        case Result::freeze: backoff.freeze(); event(slot,"dcf_freeze",backoff.remaining); break;
        case Result::wait: event(slot,"dcf_wait",backoff.remaining); break;
        case Result::stale: event(slot,"dcf_stale",0); break;
        }
        return false;
    }

public:
    void (*observer)(Tick, const char *, size_t, Tick, const std::string *) = nullptr;

    CellQueue(const std::string &filename, const std::string &logfile,
              Tick bytes, int logging, unsigned channel)
        : medium(svb::radio->path[channel / 2]), side(channel % 2),
          profile((assert_not_root(), svb::profiles[channel / 2]), channel),
          contention(svb::radio->contention[channel / 2]), backoff(profile.dcf,profile.seed),
          rng(profile.seed ^ 0x9e3779b9U), packets(profile.aqm,profile.scale), capacity(bytes)
    {
        std::ifstream in(filename);
        std::string token;
        while (in >> token) {
            Tick ms = svb::number(token);
            if (ms > UINT32_MAX || (!trace.empty() && ms < trace.back()))
                throw Exception(filename, "invalid service time");
            if (profile.dcf.slot_us && (profile.scale==1 ? ms!=trace.size()+1 :
                                       (!trace.empty() || !ms || ms>1000)))
                throw Exception(filename, "DCF requires 1 ms intervals or a single period of 1..1000 us");
            trace.push_back(ms);
        }
        if (!in.eof() || trace.empty() || !trace.back())
            throw Exception(filename, "missing or zero service period");
        if (profile.dcf.slot_us) {
            Tick expected=0;
            if (!svb::radio->interval[channel/2].compare_exchange_strong(expected,interval_us()) &&
                expected!=interval_us())
                throw Exception(filename, "DCF interval mismatch");
        }
        if (logging) {
            log.open(logfile);
            if (!log)
                throw Exception(logfile, "cannot open link log");
            if (profile.scale!=1) log << "# service_unit us base_unit ms" << std::endl;
            log << "# base timestamp: " << svb::epoch << std::endl;
        }
    }

    unsigned loss_seed() const { return profile.seed ^ (side * 0x85ebca6bU); }

    void random_loss(const std::string &data)
    {
        event(elapsed(), "loss", data.size(), &data);
    }

    void read_packet(const std::string &data)
    {
        read_packet(data,packets.classify_packets() ? svb::classify(data,profile.seed) : svb::Traffic{});
    }

    void read_packet(const std::string &data, svb::Traffic key)
    {
        Tick now = elapsed();
        const auto &steps = profile.occupancy;
        while (change + 1 < steps.size() && steps[change + 1].first <= now/profile.scale)
            ++change;
        const Tick limit = capacity - std::min(capacity, steps[change].second);
        const bool full=used>limit || data.size()>limit-used;
        const bool can_reclaim=profile.aqm=="sfq" || profile.aqm.rfind("fq_",0)==0;
        if (data.empty() || (profile.dcf.slot_us && data.size()>1504) || used>limit || data.size()>limit || (full && !can_reclaim)) {
            event(now, "overflow", data.size(), &data);
            return;
        }
        if (packets.classify_packets() && log.is_open())
            log << "# classify " << now << ' ' << key.bucket << ' ' << key.band
                << ' ' << data.size() << std::endl;
        auto &flow=packets.get(key);
        bool drop=red.drop(profile.aqm,used,limit,rng);
        if (profile.aqm=="ared")
            drop=ared.drop(now/profile.scale,used,limit,rng()/4294967296.0);
        if (profile.aqm=="pie" || profile.aqm=="fq_pie") {
            flow.pie.update(now/profile.scale,(flow.queue.empty() ? now : flow.queue.front().arrival)/profile.scale,profile.target);
            drop=flow.pie.drop(now/profile.scale,flow.bytes,profile.target,rng()/4294967296.0);
        }
        if (drop) {
            event(now,profile.aqm.c_str(),data.size(),&data);
            return;
        }
        if (full) {
            auto victim=packets.reclaim(flow,data.size(),data.size()-(limit-used),now,profile.target);
            if (victim.empty()) {
                event(now,"overflow",data.size(),&data);
                return;
            }
            used-=victim.size();
            event(now,"flow_evict",victim.size(),&victim);
        }
        if (packets.empty()) {
            /* Skip unused slots, including periods elapsed while idle. */
            if (next() < now) {
                cycle = ((now - 1) / trace.back()) * trace.back();
                index = std::lower_bound(trace.begin(), trace.end(), now - cycle)
                        - trace.begin();
            }
        }
        if (profile.dcf.slot_us && packets.empty()) {
            backoff.reset();
            backoff.draw();
            /* No countdown before this packet joined the current interval. */
            if (profile.scale!=1)
                backoff.remaining+=interval_us()-unsigned(next()-now);
        }
        packets.push(flow,key,data,now);
        used += data.size();
        announce();
        event(now, "enqueue", data.size(), &data);
    }

    template<class Output> void write_packets(Output &fd)
    {
        const Tick now = elapsed();
        while (!packets.empty() && next() <= now) {
            Tick slot = next();
            if (++index == trace.size()) {
                index = 0;
                cycle += trace.back();
            }
            if (!profile.dcf.slot_us && profile.aqm=="delay") expire(slot);
            if (packets.eligible(slot)) {
                if (access(slot)) {
                    size_t budget = 1504;
                    while (budget && !packets.empty()) {
                        expire(slot);
                        auto *flow=packets.select(slot);
                        if (!flow) break;
                        auto &p=flow->queue.front();
                        size_t sent = std::min(budget, p.left);
                        p.left -= sent;
                        budget -= sent;
                        event(slot, "service", sent, &p.data);
                        if (!p.left) {
                            fd.write(p.data);
                            used -= p.data.size();
                            if (log.is_open())
                                log << slot << " - " << p.data.size() << ' '
                                    << slot - p.arrival << std::endl;
                            packets.pop(*flow,true,slot,profile.target);
                            if (profile.dcf.slot_us) break;
                            if (profile.aqm=="delay") expire(slot);
                        }
                    }
                    if (profile.dcf.slot_us) {
                        backoff.reset();
                        if (!packets.empty()) backoff.draw();
                    }
                } else {
                    event(slot, "blocked", 0);
                }
            }
            if (packets.empty()) {
                red.average=0;
                ared.average=0;
            }
            announce();
        }
    }

    int wait_us() const
    {
        if (packets.empty()) return 65535000;
        Tick now=elapsed();
        return next()<=now ? 0 : int(std::min<Tick>(INT_MAX,(next()-now)*(1000/profile.scale)));
    }

    int wait_time() const
    {
        return int((Tick(wait_us())+999)/1000);
    }
};
