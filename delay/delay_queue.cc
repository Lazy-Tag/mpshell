/* -*-mode:c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "delay/delay_queue.hh"
#include "link/clock.hh"
#include "exception.hh"
#include "timestamp.hh"

using namespace std;

namespace {
bool is_integer_string( const string & value )
{
    return ( not value.empty() )
           and all_of( value.begin(), value.end(), [] ( const char c ) {
                   return ( c >= '0' ) and ( c <= '9' );
               } );
}

uint64_t parse_uint64( const string & value, const string & context )
{
    if ( not is_integer_string( value ) ) {
        throw Exception( context, "invalid unsigned integer: " + value );
    }

    char *end = nullptr;
    errno = 0;
    const unsigned long long parsed = strtoull( value.c_str(), &end, 10 );

    if ( errno != 0 ) {
        throw Exception( "strtoull" );
    }

    if ( end != value.c_str() + value.size() ) {
        throw Exception( context, "invalid unsigned integer: " + value );
    }

    return parsed;
}
}

DelayQueue::DelaySample::DelaySample( const uint64_t & s_start_ms,
                                      const uint64_t & s_one_way_delay_ms )
    : start_ms( s_start_ms ),
      one_way_delay_ms( s_one_way_delay_ms )
{}

DelayQueue::DelayedPacket::DelayedPacket( const uint64_t & s_release_time,
                                          const uint64_t & s_sequence,
                                          const string & s_contents )
    : release_time( s_release_time ),
      sequence( s_sequence ),
      contents( s_contents )
{}

bool DelayQueue::DelayedPacketCompare::operator()( const DelayedPacket & a,
                                                   const DelayedPacket & b ) const
{
    if ( a.release_time != b.release_time ) {
        return a.release_time > b.release_time;
    }

    return a.sequence > b.sequence;
}

DelayQueue::DelayQueue( const uint64_t & s_delay_ms )
    : fixed_delay_ms_( s_delay_ms ),
      delay_schedule_(),
      trace_period_ms_( 0 ),
      trace_repeats_( false ),
      start_timestamp_( svb::epoch ),
      next_sequence_( 0 ),
      packet_queue_()
{}

DelayQueue::DelayQueue( const string & delay_spec )
    : fixed_delay_ms_( 0 ),
      delay_schedule_(),
      trace_period_ms_( 0 ),
      trace_repeats_( false ),
      start_timestamp_( svb::epoch ),
      next_sequence_( 0 ),
      packet_queue_()
{
    if ( is_integer_string( delay_spec ) ) {
        fixed_delay_ms_ = parse_uint64( delay_spec, "delay" );
    } else {
        load_rtt_trace( delay_spec );
    }
}

void DelayQueue::load_rtt_trace( const string & filename )
{
    ifstream trace_file( filename );
    if ( not trace_file.good() ) {
        throw Exception( filename, "error opening RTT trace for reading" );
    }

    string line;
    uint64_t line_number = 0;

    while ( getline( trace_file, line ) ) {
        line_number++;

        const size_t comment_pos = line.find( '#' );
        if ( comment_pos != string::npos ) {
            line.erase( comment_pos );
        }

        istringstream line_stream( line );
        string first;
        if ( not ( line_stream >> first ) ) {
            continue;
        }

        const string context = filename + ":" + to_string( line_number );

        if ( first == "rtt-trace-v1" ) {
            string extra;
            if ( line_stream >> extra ) {
                throw Exception( context, "unexpected token after rtt-trace-v1" );
            }
            continue;
        }

        if ( ( first == "loop_ms" ) or ( first == "period_ms" ) ) {
            string period;
            string extra;
            if ( not ( line_stream >> period ) or ( line_stream >> extra ) ) {
                throw Exception( context, "expected: loop_ms <period_ms>" );
            }

            trace_period_ms_ = parse_uint64( period, context );
            trace_repeats_ = true;
            continue;
        }

        string rtt;
        string extra;
        if ( not ( line_stream >> rtt ) or ( line_stream >> extra ) ) {
            throw Exception( context, "expected: <time_ms> <rtt_ms>" );
        }

        const uint64_t start_ms = parse_uint64( first, context );
        const uint64_t rtt_ms = parse_uint64( rtt, context );

        if ( delay_schedule_.empty() ) {
            if ( start_ms != 0 ) {
                throw Exception( context, "first RTT sample must start at 0 ms" );
            }
        } else if ( start_ms <= delay_schedule_.back().start_ms ) {
            throw Exception( context, "RTT sample times must be strictly increasing" );
        }

        delay_schedule_.emplace_back( start_ms, ( rtt_ms + 1 ) / 2 );
    }

    if ( delay_schedule_.empty() ) {
        throw Exception( filename, "no RTT samples found" );
    }

    if ( trace_repeats_ ) {
        if ( trace_period_ms_ == 0 ) {
            throw Exception( filename, "loop_ms must be greater than 0" );
        }

        if ( trace_period_ms_ <= delay_schedule_.back().start_ms ) {
            throw Exception( filename, "loop_ms must be greater than the last RTT sample time" );
        }
    }
}

uint64_t DelayQueue::delay_for_time( const uint64_t & now ) const
{
    if ( delay_schedule_.empty() ) {
        return fixed_delay_ms_;
    }

    uint64_t elapsed = now - start_timestamp_;
    if ( trace_repeats_ ) {
        elapsed = elapsed % trace_period_ms_;
    }

    auto active_sample = upper_bound( delay_schedule_.begin(), delay_schedule_.end(), elapsed,
                                     [] ( const uint64_t & value, const DelaySample & sample ) {
                                         return value < sample.start_ms;
                                     } );

    if ( active_sample == delay_schedule_.begin() ) {
        return delay_schedule_.front().one_way_delay_ms;
    }

    active_sample--;
    return active_sample->one_way_delay_ms;
}

void DelayQueue::read_packet( const string & contents )
{
    const uint64_t now = timestamp();
    packet_queue_.emplace( now + delay_for_time( now ), next_sequence_++, contents );
}

void DelayQueue::write_packets( FileDescriptor & fd )
{
    while ( (!packet_queue_.empty())
            && (packet_queue_.top().release_time <= timestamp()) ) {
        fd.write( packet_queue_.top().contents );
        packet_queue_.pop();
    }
}

string DelayQueue::get_next( )
{
    if ( (!packet_queue_.empty())
            && (packet_queue_.top().release_time <= timestamp()) ) {
        auto ret = packet_queue_.top().contents;
        packet_queue_.pop();
        return ret;
    } else {
        return "";
    }
}

int DelayQueue::wait_time( void ) const
{
    if ( packet_queue_.empty() ) {
        return UINT16_MAX;
    }

    const uint64_t now = timestamp();
    if ( packet_queue_.top().release_time <= now ) {
        return 0;
    }

    return packet_queue_.top().release_time - now;
}
