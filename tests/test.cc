#include <cassert>
#include <iostream>
#include <sys/wait.h>
#include "link/rate_delay_queue.hh"

static uint64_t clock_ms, fine_us;
uint64_t timestamp() { return clock_ms; }
void assert_not_root() {}  /* This fixture opens only test-local files. */
int SystemCall(const std::string &s, int n)
{
    if (n < 0)
        throw Exception(s);
    return n;
}

static void profile(const std::string &s)
{
    std::ofstream("wifi") << s;
}

int main()
{
    std::ofstream("trace") << "1\n2\n3\n4\n";
    std::ofstream("cell") << "full tail tail 1 5\n0 0 0\n";
    profile("half tail tail 2 5\n0 0 0\n");
    svb::initialize("cell", "wifi");
    int pipefd[2];
    assert(pipe(pipefd) == 0);
    FileDescriptor output(pipefd[1]);
    FileDescriptor input(pipefd[0]);
    assert(fcntl(pipefd[0], F_SETFL, O_NONBLOCK) == 0);
    auto expect = [&](const std::string &s) {
        char buf[4096];
        ssize_t n = read(pipefd[0], buf, sizeof(buf));
        if (s.empty())
            assert(n == -1 && errno == EAGAIN);
        else
            assert(n > 0 && std::string(buf, n) == s);
    };

    svb::Medium slots;
    for (unsigned ms = 1; ms <= 10000; ++ms) {
        slots.ready[0] = slots.ready[1] = ms;
        unsigned winner = ms % 2;
        assert(!slots.acquire(1 - winner, ms));
        assert(slots.acquire(winner, ms));
        assert(!slots.acquire(1 - winner, ms));
        assert(slots.acquire(winner, ms));
    }
    slots.ready[0] = slots.ready[1] = svb::idle;
    assert(slots.acquire(0, 10002));
    assert(slots.acquire(1, 10001));
    assert(!slots.acquire(1, 10002 - svb::Medium::history));

    RateDelayQueue up("0", 0, 4096, "trace", "up", 1, 2);
    RateDelayQueue down("0", 0, 4096, "trace", "down", 1, 3);
    up.read_packet("ACK");
    down.read_packet("data");
    up.write_packets(output);
    down.write_packets(output);
    clock_ms = 1;
    pid_t child = fork();
    assert(child >= 0);
    if (!child) {
        down.write_packets(output);
        _exit(0);
    }
    int status;
    assert(waitpid(child, &status, 0) == child && status == 0);
    assert(svb::radio->path[1].ready[1].load() == svb::idle);
    up.write_packets(output);
    expect("data");
    clock_ms = 2;
    up.write_packets(output);
    expect("ACK");

    CellQueue a("trace", "", 4000, 0, 0), b("trace", "", 4000, 0, 1);
    a.read_packet("ACK");
    b.read_packet("data");
    a.write_packets(output);
    b.write_packets(output);
    expect("ACKdata");
    a.read_packet(std::string(1505, 'x'));
    clock_ms = 3;
    a.write_packets(output);
    expect("");
    clock_ms = 4;
    a.write_packets(output);
    expect(std::string(1505, 'x'));

    profile("half tail tail 9 2\n0 0 0\n5 999 0\n6 0 0\n");
    CellQueue limited("trace", "limit", 3, 1, 2);
    limited.read_packet("abc");
    clock_ms = 5;
    limited.read_packet("X");
    limited.write_packets(output);
    limited.read_packet("Y");
    expect("abc");
    clock_ms = 6;
    limited.read_packet("def");
    limited.write_packets(output);
    expect("def");
    profile("full delay red 7 2\n0 0 0\n");
    std::ofstream("slow") << "10\n";
    CellQueue latency("slow", "latency", 100, 1, 2);
    latency.read_packet("late");
    CellQueue red("slow", "redlog", 100, 1, 3);
    red.read_packet(std::string(85, 'x'));
    for (int i = 0; i < 15; ++i)
        red.read_packet("r");
    clock_ms = 10;
    latency.write_packets(output);
    expect("");
    red.write_packets(output);
    char discard[256];
    assert(read(pipefd[0], discard, sizeof(discard)) > 0);
    std::ifstream events("redlog");
    std::string line;
    bool found = false;
    while (std::getline(events, line))
        found |= line.find(" red ") != std::string::npos;
    assert(found);

    /* An in-flight packet survives expiry. Its waiting successor must
       still be checked before consuming the remainder of the same grant. */
    profile("full delay tail 7 2\n0 0 0\n");
    std::ofstream("split") << "11\n15\n";
    CellQueue split("split", "splitlog", 4096, 1, 2);
    split.read_packet(std::string(1505,'q'));
    split.read_packet("must expire");
    clock_ms = 11;
    split.write_packets(output);
    clock_ms = 15;
    split.write_packets(output);
    expect(std::string(1505,'q'));
    RateDelayQueue lost("0", 1, 4096, "trace", "drops", 1, 2);
    lost.read_packet("lost");
    lost.write_packets(output);
    std::ifstream drops("drops");
    found = false;
    while (std::getline(drops, line))
        found |= line.find(" loss 4 ") != std::string::npos;
    assert(found);
    try {
        RateDelayQueue invalid("0", -1, 4096, "trace", "", 0, 2);
        assert(false);
    } catch (const Exception &) {}
    for (auto bad : {"half nope tail 1 1\n0 0 0", "x tail tail 1 1\n0 0 0",
                     "half tail tail 1 1\n0 0 -1", "half tail tail 1 1\n0 0 0\n0 1 2",
                     "half tail tail 1 1\n0 0 18446744073709551616"}) {
        profile(bad);
        try {
            CellQueue invalid("trace", "", 100, 0, 2);
            assert(false);
        } catch (const Exception &) {}
    }
    std::ofstream("zero") << "0\n";
    try {
        CellQueue invalid("zero", "", 100, 0, 0);
        assert(false);
    } catch (const Exception &) {}
    using Outcome=svb::Contention::Result;
    svb::Contention channel;
    unsigned x=52,y=79;
    channel.announce(0,1,x);
    channel.announce(1,1,y);
    assert(channel.decide(1,1,250,y)==Outcome::freeze && y==27);
    assert(channel.decide(0,1,250,x)==Outcome::grant && !x);
    x=300;
    assert(channel.decide(0,2,250,x)==Outcome::wait && x==50);
    x=y=34;
    channel.announce(0,3,x);
    channel.announce(1,3,y);
    assert(channel.decide(0,3,250,x)==Outcome::collision);
    assert(channel.decide(1,3,250,y)==Outcome::collision);
    svb::Backoff cw({3,7,2,9,34},123);
    cw.draw();
    assert(cw.remaining>=34 && (cw.remaining-34)%9==0);
    cw.remaining=17;
    cw.freeze();
    assert(cw.remaining==52);
    assert(cw.retry() && cw.cw==7);
    assert(cw.retry() && cw.cw==7);
    assert(!cw.retry());
    cw.reset();
    assert(cw.cw==3 && !cw.attempts);

    svb::clock_us=[](){return fine_us;};
    std::ofstream("micro") << "250\n";
    profile("half tail tail 17 5 us dcf 0 0 1 9 34\n0 0 0\n");
    CellQueue tx("micro","microtx",4096,1,2), rx("micro","microrx",4096,1,3);
    fine_us=100;
    tx.read_packet("dropA");
    rx.read_packet("dropB");
    assert(tx.wait_us()==150);
    fine_us=249;
    tx.write_packets(output);
    expect("");
    fine_us=250;
    rx.write_packets(output);
    tx.write_packets(output);
    assert(tx.wait_us()==250 && rx.wait_us()==250);
    fine_us=500;
    tx.write_packets(output);
    rx.write_packets(output);
    expect("");
    assert(tx.wait_time()==UINT16_MAX && rx.wait_time()==UINT16_MAX);
    std::ifstream log("microtx");
    int collisions=0, drops_seen=0;
    while (std::getline(log,line)) {
        collisions+=line.find(" dcf_collision ")!=std::string::npos;
        drops_seen+=line.find(" retry_drop ")!=std::string::npos;
    }
    assert(collisions==2 && drops_seen==1);
    fine_us=501;
    tx.read_packet("a");
    tx.read_packet("b");
    fine_us=750;
    tx.write_packets(output);
    expect("a");
    fine_us=1000;
    tx.write_packets(output);
    expect("b");
    for (auto bad : {"full tail tail 1 5 us dcf 3 7 1 9 34",
                     "half tail tail 1 5 us dcf 2 7 1 9 34",
                     "half tail tail 1 5 us dcf 3 7 1 0 34",
                     "half tail tail 1 5 us dcf 7 3 1 9 34"}) {
        profile(std::string(bad)+"\n0 0 0\n");
        try {
            CellQueue invalid("micro","",100,0,2);
            assert(false);
        } catch (const Exception &) {}
    }
    std::cout << "PASS sub-ms deadlines, contention, freeze, collision, retry limits and rejection\n";
    std::cout << "PASS duplex, dynamic capacity, AQM, packet boundaries, rejection\n";
}
