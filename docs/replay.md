# Replay two network paths

[简体中文](zh-CN/replay.md) · [mpshell](../README.md)

## Run with XPlayer

Follow [Setup](../README.md#setup) for the complete testbed.
[XPlayer’s launcher](https://github.com/litonglab/XPlayer/blob/main/script/run_test.py)
creates an isolated namespace, enables IPv4 forwarding there and installs a
temporary setuid copy of mpshell. Start the launcher as a regular user.
The executable in `build/mpshell/` is the unprivileged build output.

## Standalone build

From the mpshell repository root on Ubuntu, build just the emulator.

```bash
sudo apt-get update
sudo apt-get install -y build-essential iproute2 iptables protobuf-compiler libprotobuf-dev
mkdir -p build
printf '#define IP "%s"\n#define IPTABLES "%s"\n' \
    "$(command -v ip)" "$(command -v iptables)" > build/config.h
protoc -I protobufs --cpp_out=build protobufs/http_record.proto
c++ -std=c++17 -O2 -pthread -Ibuild -I. \
    ezio.cc netdevice.cc timestamp.cc child_process.cc signalfd.cc \
    socket.cc address.cc system_runner.cc nat.cc util.cc dns_proxy.cc \
    get_address.cc poller.cc bytestream_queue.cc cell_queue.cc delay_queue.cc \
    ferry.cc packetshell.cc mpshell.cc rate_delay_queue.cc -lrt -o build/mpshell
```

This produces `build/mpshell`. Direct execution requires an administrator-provisioned
setuid installation, a non-root caller, IPv4 forwarding and `/dev/net/tun`.
Running the binary with `sudo` fails the real user ID check.

## Command line

With a provisioned `mpshell` on `PATH`, run this example from the XPlayer root
to list the emulated interfaces `ingress-cell` and `ingress-wifi`. The two
paths use independent delay files, 64 KiB queues and no configured loss.

```bash
cell=third_party/short-video_streaming_trace_set/trace_set/cellular/00
wifi=third_party/short-video_streaming_trace_set/trace_set/wifi/00
mpshell \
    "$cell.rtt" "$cell.up" "$cell.down" 0 0 65536 65536 /dev/null /dev/null \
    "$wifi.rtt" "$wifi.up" "$wifi.down" 0 0 65536 65536 /dev/null /dev/null \
    0 /sbin/ip -br address
```

Supply nine arguments per path, **cellular first, Wi-Fi second**. Finish with
the logging flag (`0` off, `1` on), then the program and its arguments.

| Within each path | Argument | Unit or meaning |
| --- | --- | --- |
| 1 | Delay | Integer one-way delay in ms, or a file of full RTTs |
| 2, 3 | Uplink, downlink | Packet schedules in ms |
| 4, 5 | Uplink, downlink loss | Fractions, e.g. `0.01` for 1% |
| 6, 7 | Uplink, downlink queue limits | Bytes |
| 8, 9 | Uplink, downlink logs | File paths, required even with logging off |

## Timing

A fixed value of `40` adds 40 ms in each direction. In a trace, an RTT of
`40` adds 20 ms per direction. For odd RTTs the emulator rounds each half up.

```text
rtt-trace-v1
loop_ms 5000
0    140
1000 40
2500 81
```

The example gives one-way delays of 70, 20 and 41 ms. The first sample must
start at zero. Times increase strictly, and each value holds until the next
sample. With `loop_ms` the schedule restarts at 5000 ms. The period must exceed
the last sample time. Omit it to keep the last value indefinitely.

A packet schedule has one nondecreasing timestamp per delivery opportunity.
Equal timestamps allow multiple opportunities in the same millisecond.
[CellQueue](../cell_queue.cc) cycles at the final timestamp. The RTT file has
its own clock, so its period can differ from the packet schedule.

With logging enabled, `+` marks arrivals at the link queue, `#` marks delivery
opportunities and `-` marks departures. The last field of a departure is
the time spent in the link queue in milliseconds.
