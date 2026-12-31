# mpshell · svb

[English](README.md)

本分支基于 [mpshell](https://github.com/yangfurong/mahimahi_mpshell/tree/5c4d475069ddbf8be06f5e46b09fed5b8628a878)，供 ShortVBench 使用。两个 TUN 路径各有独立的上下行队列。许可见 [COPYING](COPYING)。

| 子目录 | 职责 |
|---|---|
| [aqm](aqm/) | RED、Gentle RED、ARED、CoDel、PIE、流分类与调度 |
| [link](link/) | 共享时钟、双工仲裁、动态容量、服务轨迹和逐包统计 |
| [delay](delay/) | 毫秒级固定单向时延或 RTT 轨迹 |
| [wifi](wifi/) | 双向 DCF 竞争、退避与重试上限 |
| [tests](tests/) | 确定性正反测试 |

## 构建和检查

```sh
./build-svb.sh test
./build-svb.sh build ./build
```

测试需要 Bash 和 C++17。Linux 构建另需 iproute2、iptables 和 protoc。两条命令都以普通用户运行。第二条生成 `build/mpshell-svb` 并打印 SHA-256。ShortVBench 在独立测试命名空间运行该程序，不要在宿主机安装 setuid 程序。可向构建命令传入第三个参数，即提交 `e93b380` 的源码目录，额外生成对照程序。

## 链路配置

保留每条路径的九个位置参数，之后依次传入 `log_on cell_profile wifi_profile program [args...]`。时延字段可填整数毫秒或从零开始、时间严格递增的 `time_ms rtt_ms` 文件。每个配置文件首行依次为双工模式、上下行队列、种子、目标毫秒数、可选的 `us` 和可选的 `dcf cw_min cw_max retries slot_us difs_us`。后续各行写毫秒时间和上下行已占用字节，从零开始且时间严格递增。例如

```text
full tail fq_codel 42 5 us
0 0 0
500 0 3008
1000 0 0
```

可选队列为 `tail red gentle_red ared delay codel pie fq_codel fq_pie fq_nocodel sfq pfifo_fast`。每个服务时刻提供 1504 字节，轨迹周期循环，默认单位为毫秒，指定 `us` 后改用微秒。DCF 要求半双工、双向等周期。微秒轨迹各写一个 1 到 1000 的整数，例如 250，配合 `half tail tail 42 5 us dcf 15 1023 7 9 34`。该模型仅描述一条路径两个方向的竞争，未模拟完整无线物理层。
