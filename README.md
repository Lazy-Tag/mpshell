# mpshell · svb

[中文](README.zh-CN.md)

The `svb` branch extends [mpshell](https://github.com/yangfurong/mahimahi_mpshell/tree/5c4d475069ddbf8be06f5e46b09fed5b8628a878) for ShortVBench. It preserves the two TUN paths and runs four directional queues. See [COPYING](COPYING).

| Directory | Responsibility |
|---|---|
| [aqm](aqm/) | RED, Gentle RED, ARED, CoDel, PIE, flow classification and scheduling |
| [link](link/) | Shared clock, duplex grants, capacity changes, service traces and packet accounting |
| [delay](delay/) | Fixed one-way delay or RTT traces in milliseconds |
| [wifi](wifi/) | Two-way DCF contention, backoff and retry limits |
| [tests](tests/) | Deterministic positive and rejection tests |

## Build and check

```sh
./build-svb.sh test
./build-svb.sh build ./build
```

Tests require Bash and C++17. Building the TUN executable on Linux also requires iproute2, iptables and protoc. Both commands run unprivileged. The second emits `build/mpshell-svb` and its SHA-256. ShortVBench launches the binary inside a private test namespace. Do not install it setuid on the host. The optional third argument to the build command is a stock source directory at commit `e93b380` for a separate control binary.

## Profiles

After the two traditional groups of nine arguments, pass `log_on cell_profile wifi_profile program [args...]`. Each delay field accepts a whole number of milliseconds or a file of increasing `time_ms rtt_ms` rows starting at zero. A profile contains the duplex mode, uplink and downlink policies, seed, target in ms, optional `us` and optional `dcf cw_min cw_max retries slot_us difs_us`. Subsequent rows give time in ms and occupied up/down bytes. Start at zero and use strictly increasing times. For example,

```text
full tail fq_codel 42 5 us
0 0 0
500 0 3008
1000 0 0
```

Policies are `tail red gentle_red ared delay codel pie fq_codel fq_pie fq_nocodel sfq pfifo_fast`. A service timestamp grants 1504 bytes. Timestamps repeat each trace period in milliseconds or, with `us`, microseconds. DCF requires half duplex and equal periods in both directions. Use one value from 1 to 1000 in each microsecond trace, for example 250 with `half tail tail 42 5 us dcf 15 1023 7 9 34`. The contention model covers two directions of one path. It does not simulate a full wireless PHY.
