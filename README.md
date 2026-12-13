<h1 align="center">mpshell</h1>

<p align="center">
  <a href="https://github.com/litonglab/XPlayer"><img src="https://img.shields.io/badge/NSDI%20%2727-Amphi-0f766e" alt="Amphi NSDI ’27"></a>
  <a href="https://github.com/litonglab/XPlayer/tree/main/third_party"><img src="https://img.shields.io/badge/XPlayer-Emulator-2563eb" alt="XPlayer emulator"></a>
  <a href="COPYING"><img src="https://img.shields.io/badge/License-GPLv3-397642" alt="GPLv3"></a>
  <a href="#setup"><img src="https://img.shields.io/badge/Platform-Linux-555" alt="Linux"></a>
</p>

<p align="center">
  <a href="#replay">Replay</a> ·
  <a href="#setup">Setup</a> ·
  <a href="#development">Development</a> ·
  <a href="README.zh-CN.md">简体中文</a>
</p>

**mpshell** replays Wi-Fi and cellular paths side by side for
[XPlayer](https://github.com/litonglab/XPlayer). It extends
[mahimahi_mpshell](https://github.com/yangfurong/mahimahi_mpshell), a multipath
version of [Mahimahi](https://github.com/ravinet/mahimahi), with time-varying
round-trip delays.

## Replay

Each path has its own packet delivery schedule, delay, loss rate and queue
limit. A delay drop can let a later packet leave the delay queue first.

| Packet | Arrival | RTT at arrival | One-way delay | Ready for transmission |
| --- | ---: | ---: | ---: | ---: |
| A | 990 ms | 140 ms | 70 ms | 1060 ms |
| B | 1000 ms | 40 ms | 20 ms | 1020 ms |

Packet B arrives 10 ms later but becomes eligible 40 ms earlier. The link
trace determines when it can actually leave the transmission queue.

[Replay guide](docs/replay.md) · [Wi-Fi and cellular traces](https://github.com/Lazy-Tag/short-video_streaming_trace_set)

## Setup

On Ubuntu 22.04, use a regular account with passwordless sudo, Linux network
namespaces and `/dev/net/tun`. XPlayer builds the emulator, starts it in an
isolated environment and runs Amphi against all nine baselines.

```bash
git clone https://github.com/litonglab/XPlayer.git
cd XPlayer
./install.sh
./script/run_test.py -m 1
```

The installer builds `build/mpshell/mpshell` in XPlayer. The launcher puts
results under `result/stats_<timestamp>/`. To build only the emulator,
follow the [standalone build](docs/replay.md#standalone-build).

## Development

| Task | Source |
| --- | --- |
| Parse the two paths and launch a program | [Command line](mpshell.cc) · [Packet shell](packetshell.cc) |
| Apply delay and loss | [Delay queue](delay_queue.cc) · [Loss and rate control](rate_delay_queue.cc) |
| Replay link capacity and write logs | [Link queue](cell_queue.cc) · [Packet size](cell_queue.hh) |

[XPlayer experiments](https://github.com/litonglab/XPlayer/blob/main/docs/experiments.md) · [GNU GPL v3](COPYING)
