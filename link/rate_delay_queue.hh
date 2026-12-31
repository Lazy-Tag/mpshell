/* -*-mode:c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

#ifndef RATE_DELAY_QUEUE_HH
#define RATE_DELAY_QUEUE_HH

#include <algorithm>
#include <string>
#include <fstream>
#include <memory>

#include "link/cell_queue.hh"
#include "delay/delay_queue.hh"
#include "timestamp.hh"

class RateDelayQueue
{
/* Delay Queue followed by cell queue in series */
private:
    DelayQueue delay_queue_;
    CellQueue cell_queue_;
    float loss;
    std::mt19937 rng;

public:
    RateDelayQueue( const std::string & s_delay, const float & s_loss,
                    const uint64_t s_queue_size, const std::string & filename, 
                    const std::string & logfile, const int & log_on, unsigned channel ) :
                    delay_queue_( s_delay ), cell_queue_( filename, logfile, s_queue_size, log_on, channel ),
                    loss(s_loss) {
                        if (!(loss >= 0 && loss <= 1)) throw Exception("loss probability"); rng.seed(cell_queue_.loss_seed());
                    }

    void read_packet( const std::string & contents ) {
        delay_queue_.read_packet(contents);
    }

    void write_packets( FileDescriptor & fd );

    int wait_us() const {
        return std::min(int(std::min(2147483,delay_queue_.wait_time())*1000),
                        cell_queue_.wait_us());
    }
    int wait_time( void ) const { 
        return std::min(delay_queue_.wait_time(), cell_queue_.wait_time()); 
    }
};

#endif /* RATE_DELAY_QUEUE_HH */
