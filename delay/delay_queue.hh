/* -*-mode:c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

#ifndef DELAY_QUEUE_HH
#define DELAY_QUEUE_HH

#include <queue>
#include <vector>
#include <cstdint>
#include <string>

#include "file_descriptor.hh"

class DelayQueue
{
private:
    struct DelaySample
    {
        uint64_t start_ms;
        uint64_t one_way_delay_ms;

        DelaySample( const uint64_t & s_start_ms, const uint64_t & s_one_way_delay_ms );
    };

    struct DelayedPacket
    {
        uint64_t release_time;
        uint64_t sequence;
        std::string contents;

        DelayedPacket( const uint64_t & s_release_time,
                       const uint64_t & s_sequence,
                       const std::string & s_contents );
    };

    struct DelayedPacketCompare
    {
        bool operator()( const DelayedPacket & a, const DelayedPacket & b ) const;
    };

    uint64_t fixed_delay_ms_;
    std::vector< DelaySample > delay_schedule_;
    uint64_t trace_period_ms_;
    bool trace_repeats_;
    uint64_t start_timestamp_;
    uint64_t next_sequence_;
    std::priority_queue< DelayedPacket,
                         std::vector< DelayedPacket >,
                         DelayedPacketCompare > packet_queue_;
    /* release timestamp, contents */

    uint64_t delay_for_time( const uint64_t & now ) const;
    void load_rtt_trace( const std::string & filename );

public:
    DelayQueue( const uint64_t & s_delay_ms );
    DelayQueue( const std::string & delay_spec );

    void read_packet( const std::string & contents );

    void write_packets( FileDescriptor & fd );

    std::string get_next( void );

    int wait_time( void ) const;
};

#endif /* DELAY_QUEUE_HH */
