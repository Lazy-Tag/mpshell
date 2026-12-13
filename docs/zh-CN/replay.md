# 双路径回放

[English](../replay.md) · [mpshell](../../README.zh-CN.md)

## 在 XPlayer 中运行

完整实验环境见[安装说明](../../README.zh-CN.md#安装)。[XPlayer 启动脚本](https://github.com/litonglab/XPlayer/blob/main/script/run_test.py)会创建隔离的命名空间，在其中开启 IPv4 转发并临时安装带 setuid 权限的 mpshell。请用普通用户运行启动脚本。`build/mpshell/` 中的编译产物本身没有提权权限。

## 单独编译

在 Ubuntu 上进入 mpshell 仓库根目录，运行以下命令编译仿真器。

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

输出文件为 `build/mpshell`。直接运行需要管理员配置好 setuid 安装、IPv4 转发和 `/dev/net/tun`。调用者必须是普通用户，直接用 `sudo` 启动会触发真实用户 ID 检查。

## 命令行

如果 `PATH` 中已有配置好权限的 `mpshell`，可以在 XPlayer 根目录运行以下示例，查看虚拟网卡 `ingress-cell` 和 `ingress-wifi`。两条路径各自读取时延文件，每个方向的队列容量为 64 KiB，配置的丢包率为零。

```bash
cell=third_party/short-video_streaming_trace_set/trace_set/cellular/00
wifi=third_party/short-video_streaming_trace_set/trace_set/wifi/00
mpshell \
    "$cell.rtt" "$cell.up" "$cell.down" 0 0 65536 65536 /dev/null /dev/null \
    "$wifi.rtt" "$wifi.up" "$wifi.down" 0 0 65536 65536 /dev/null /dev/null \
    0 /sbin/ip -br address
```

每条路径有九个参数，**先填蜂窝路径，再填 Wi-Fi 路径**。最后依次传入日志开关（`0` 关闭，`1` 开启）、程序及其参数。

| 每组中的位置 | 参数 | 单位或含义 |
| --- | --- | --- |
| 1 | 时延 | 整数表示单向时延（毫秒），文件记录完整 RTT |
| 2、3 | 上行、下行轨迹 | 每次发送机会的时间，单位为毫秒 |
| 4、5 | 上行、下行丢包率 | 小数形式，如 `0.01` 表示 1% |
| 6、7 | 上行、下行队列容量 | 字节 |
| 8、9 | 上行、下行日志 | 文件路径，关闭日志时也要占位 |

## 时间规则

固定参数 `40` 表示每个方向增加 40 ms。轨迹中的 RTT 为 `40` 时，每个方向增加 20 ms。奇数 RTT 除以二后向上取整。

```text
rtt-trace-v1
loop_ms 5000
0    140
1000 40
2500 81
```

示例中三个时段的单向时延分别是 70、20 和 41 ms。首个采样时间必须为零，后续时间严格递增，每个值持续到下一个采样点。`loop_ms` 指定的周期必须大于最后一个采样时间。此处从 5000 ms 起重新回放，省略该行则一直沿用最后一个值。

包轨迹的每行表示一次发送机会，时间戳可以相同，但不能递减。[链路队列](../../cell_queue.cc)以最后一个时间戳为周期循环。RTT 轨迹有独立的周期，两者可以不同。

开启日志后，`+` 表示进入链路队列，`#` 表示发送机会，`-` 表示数据包离开队列。离队记录的最后一列是包在链路队列中的等待时间，单位为毫秒。
