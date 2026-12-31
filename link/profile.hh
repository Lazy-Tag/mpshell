#pragma once

#include <fstream>
#include <sstream>
#include <vector>
#include "exception.hh"
#include "aqm/aqm.hh"
#include "wifi/dcf.hh"

namespace svb {
inline Tick number(const std::string &s)
{
    if (s.empty() || s.find_first_not_of("0123456789") != std::string::npos)
        throw Exception("link profile", "expected unsigned decimal");
    Tick n = 0;
    for (char c : s) {
        unsigned digit = c - '0';
        if (n > (UINT64_MAX - digit) / 10)
            throw Exception("link profile", "integer overflow");
        n = 10 * n + digit;
    }
    return n;
}

struct Profile {
    bool half;
    DcfConfig dcf;
    Tick scale=1;
    std::string aqm;
    unsigned seed;
    Tick target;
    std::vector<std::pair<Tick, Tick>> occupancy;

    Profile(const std::string &file, unsigned channel)
    {
        std::ifstream in(file);
        std::string line, mode, up, down, rng, limit, extra;
        std::getline(in, line);
        std::istringstream header(line);
        if (!(header >> mode >> up >> down >> rng >> limit) ||
            (mode != "half" && mode != "full") || number(rng) > UINT32_MAX ||
            !number(limit))
            throw Exception(file, "expected duplex up_aqm down_aqm seed target_ms");
        if (header >> extra) {
            if (extra=="us") {
                scale=1000;
                extra.clear();
                header >> extra;
            }
            if (!extra.empty()) {
                std::string lo, hi, retry, slot, difs, junk;
                if (extra != "dcf" || mode != "half" ||
                    !(header >> lo >> hi >> retry >> slot >> difs) || header >> junk)
                    throw Exception(file, "expected half duplex and dcf cw_min cw_max retries slot_us difs_us");
                Tick a=number(lo), b=number(hi), r=number(retry), n=number(slot), d=number(difs);
                if (a>b || b>65535 || (a & (a+1)) || (b & (b+1)) ||
                    r>15 || !n || n>1000 || !d || d>1000)
                    throw Exception(file, "invalid DCF parameters");
                dcf={unsigned(a),unsigned(b),unsigned(r),unsigned(n),unsigned(d)};
            }
        }
        for (const auto &q : {up, down})
            if (!queue_policy(q))
                throw Exception(file, "unknown AQM");
        half = mode == "half";
        aqm = channel % 2 ? down : up;
        seed = unsigned(number(rng)) + channel;
        target = number(limit);
        while (std::getline(in, line)) {
            std::istringstream row(line);
            std::string t, a, b;
            if (!(row >> t >> a >> b) || row >> extra)
                throw Exception(file, "expected ms occupied_up_bytes occupied_down_bytes");
            Tick ms = number(t), u = number(a), d = number(b);
            if (occupancy.empty() ? ms != 0 : ms <= occupancy.back().first)
                throw Exception(file, "start at zero and increase strictly");
            occupancy.emplace_back(ms, channel % 2 ? d : u);
        }
        if (!in.eof() || occupancy.empty())
            throw Exception(file, "missing occupancy data");
    }
};
}
