#include <cassert>
#include <iostream>
#include "link/cell_queue.hh"

static uint64_t now;
uint64_t timestamp() { return now; }
void assert_not_root() {}
struct Sink {
    std::string ids;
    void write(const std::string &s) { ids+=s[0]; }
};
static std::map<std::string,unsigned> actions;
static void observe(uint64_t, const char *kind, size_t, uint64_t, const std::string *)
{
    actions[kind]++;
}

static CellQueue make(const std::string &name, unsigned bytes=900000)
{
    now=0;
    actions.clear();
    std::ofstream("policy") << "full " << name << " tail 17 5\n0 0 0\n";
    return CellQueue("ticks","",bytes,0,0);
}

static std::string packet(unsigned tos, unsigned src)
{
    std::string s(32,0);
    s[2]=8; s[4]=0x45; s[5]=char(tos); s[13]=17; s[24]=char(src);
    return s;
}

int main()
{
    std::ofstream("ticks") << "1\n";
    svb::initialize("policy","policy");
    svb::Codel c;
    assert(!c.drop(10,6,9000,5));
    assert(!c.drop(109,50,9000,5));
    assert(c.drop(110,50,9000,5) && c.next==210);
    assert(c.drop(210,50,9000,5) && c.next==280);
    assert(!c.drop(280,50,1504,5) && !c.dropping);
    assert(!c.drop(281,2,9000,5));
    svb::AdaptiveRed a;
    for (int i=0;i<100;i++) a.drop(i,70,100,1.);
    a.adapt(500);
    assert(a.maximum>.1);
    a.average=0;
    a.adapt(1500);
    assert(a.maximum<.1);
    svb::Pie pie;
    pie.update(0,0,5);
    pie.update(149,0,5);
    assert(pie.probability>0 && !pie.drop(149,6000,5,0));
    pie.update(300,0,5);
    assert(pie.drop(300,6000,5,0) && !pie.drop(300,1500,5,0));
    auto x=packet(0,1);
    unsigned key=svb::classify(x,9).bucket;
    x[5]=3; x[8]=9; x+="changing payload";
    assert(key==svb::classify(x,9).bucket);
    assert(key!=svb::classify(packet(0,2),9).bucket);
    assert(svb::classify(packet(16,1),9).band==0);
    assert(svb::classify(packet(8,1),9).band==2);
    for (unsigned n=0;n<24;n++) assert(svb::classify(x.substr(0,n),9).bucket==0);
    for (std::string name:{"sfq","fq_nocodel","fq_codel","fq_pie","pfifo_fast",
                            "codel","ared","pie","red","gentle_red","delay","tail"}) {
        auto q=make(name);
        Sink sink;
        q.observer=observe;
        q.read_packet(std::string(1505,'a'),{1,2});
        now=1;
        q.write_packets(sink);
        assert(sink.ids.empty());
        q.read_packet("b",{2,0});
        now=2;
        q.write_packets(sink);
        assert(sink.ids=="ab" && actions["enqueue"]==2);
        assert(q.wait_time()==UINT16_MAX);
    }
    for (std::string kind:{"sfq","fq_codel","fq_nocodel","fq_pie","pfifo_fast","tail"}) {
        auto q=make(kind);
        Sink sink;
        q.read_packet(std::string(1504,'a'),{1,2});
        q.read_packet("b",{1,2});
        q.read_packet("c",{2,0});
        now=4;
        q.write_packets(sink);
        assert(sink.ids==(kind=="pfifo_fast" ? "cab" : kind=="tail" ? "abc" : "acb"));
    }
    for (std::string name:{"sfq","fq_codel","fq_nocodel","fq_pie"}) {
        auto q=make(name,3009);
        Sink sink;
        q.observer=observe;
        q.read_packet(std::string(1505,'a'),{1,1});
        q.read_packet(std::string(1504,'b'),{1,1});
        now=1;
        q.write_packets(sink);
        q.read_packet("c",{2,1});
        assert(actions["flow_evict"]==1);
        now=10;
        q.write_packets(sink);
        assert(sink.ids=="ac");
        q.read_packet(std::string(3009,'d'),{1,1});
        q.read_packet("e",{2,1});
        assert(actions["overflow"]==1);
    }
    for (std::string name:{"ared","codel","fq_codel","pie","fq_pie","gentle_red"}) {
        auto q=make(name);
        q.observer=observe;
        Sink sink;
        for (now=1;now<=2500;now++) {
            q.read_packet(std::string(1200,'x'));
            q.read_packet(std::string(1200,'x'));
            q.write_packets(sink);
        }
        assert(actions[name]>0);
        now+=3000;
        q.write_packets(sink);
        assert(actions["enqueue"]==sink.ids.size()+
               ((name=="codel" || name=="fq_codel") ? actions[name] : 0));
        assert(actions[name]+actions["overflow"]+sink.ids.size()==5000);
        std::cout << name << " active=" << actions[name] << " overflow=" << actions["overflow"] << "\n";
    }
    std::cout << "PASS AQM clocks, conservation, classification, DRR, priority and split packets\n";
}
