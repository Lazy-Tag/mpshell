<h1 align="center">mpshell</h1>

<p align="center">
  <a href="https://github.com/litonglab/XPlayer"><img src="https://img.shields.io/badge/NSDI%20%2727-Amphi-0f766e" alt="Amphi NSDI ’27"></a>
  <a href="https://github.com/litonglab/XPlayer/tree/main/third_party"><img src="https://img.shields.io/badge/XPlayer-Emulator-2563eb" alt="XPlayer emulator"></a>
  <a href="COPYING"><img src="https://img.shields.io/badge/License-GPLv3-397642" alt="GPLv3"></a>
  <a href="#安装"><img src="https://img.shields.io/badge/Platform-Linux-555" alt="Linux"></a>
</p>

<p align="center">
  <a href="#轨迹回放">轨迹回放</a> ·
  <a href="#安装">安装</a> ·
  <a href="#开发">开发</a> ·
  <a href="README.md">English</a>
</p>

**mpshell** 为 [XPlayer](https://github.com/litonglab/XPlayer) 同时回放 Wi-Fi 和蜂窝网络的链路条件。它基于 [Mahimahi](https://github.com/ravinet/mahimahi) 的多路径扩展 [mahimahi_mpshell](https://github.com/yangfurong/mahimahi_mpshell)，增加了对时变往返时延（RTT）的支持。

## 轨迹回放

两条路径分别配置收发包时间表、时延、丢包率和队列容量。RTT 突然下降时，后到的数据包可能先离开时延队列。

| 数据包 | 到达时间 | 到达时的 RTT | 单向时延 | 可进入发送队列的时间 |
| --- | ---: | ---: | ---: | ---: |
| A | 990 ms | 140 ms | 70 ms | 1060 ms |
| B | 1000 ms | 40 ms | 20 ms | 1020 ms |

B 比 A 晚到 10 ms，却能提前 40 ms 进入发送队列。具体发送时间还取决于链路轨迹。

[回放指南](docs/zh-CN/replay.md) · [Wi-Fi 和蜂窝网络轨迹](https://github.com/Lazy-Tag/short-video_streaming_trace_set)

## 安装

在 Ubuntu 22.04 上使用有免密 sudo 权限的普通用户，并确保系统支持网络命名空间和 `/dev/net/tun`。XPlayer 会编译仿真器，在隔离环境中启动它，然后对比 Amphi 和全部 9 个基线。

```bash
git clone https://github.com/litonglab/XPlayer.git
cd XPlayer
./install.sh
./script/run_test.py -m 1
```

安装脚本将仿真器编译到 XPlayer 的 `build/mpshell/mpshell`，实验结果写入 `result/stats_<timestamp>/`。只需仿真器时，参见[单独编译](docs/zh-CN/replay.md#单独编译)。

## 开发

| 任务 | 代码入口 |
| --- | --- |
| 解析双路径参数并启动程序 | [命令行](mpshell.cc) · [运行环境](packetshell.cc) |
| 模拟时延和丢包 | [时延队列](delay_queue.cc) · [丢包与速率控制](rate_delay_queue.cc) |
| 回放链路容量并写入日志 | [链路队列](cell_queue.cc) · [包大小](cell_queue.hh) |

[XPlayer 实验指南](https://github.com/litonglab/XPlayer/blob/main/docs/zh-CN/experiments.md) · [GNU GPL v3](COPYING)
