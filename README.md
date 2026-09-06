# mpshell

The XPlayer multipath network emulator, derived from mahimahi.

## Upstream and branches

The original upstream is [yangfurong/mahimahi_mpshell](https://github.com/yangfurong/mahimahi_mpshell). This independent repository preserves its history and the local XPlayer reproduction branch.

- `main` and `mpshell` retain the original upstream branch heads.
- `exp/xplayer-reproduction` retains the existing XPlayer source snapshot at `3b37f4b2c6f987f322920c6729ce93b0ea041520`.
- `perf/xplayer-integration` adds repository attribution and is the branch pinned by XPlayer at `third_party/mpshell`.

The integration branch preserves the reproduction branch's emulator source bytes. Installed `mpshell` setup and privileges remain independent of Git submodule initialization.

Multipath RTT trace format
--------------------------

`mpshell` keeps the original fixed-delay syntax: if `cell_delay_or_rtt_trace`
or `wifi_delay_or_rtt_trace` is an unsigned integer, it is used as the legacy
one-way propagation delay in milliseconds.

If either argument is not an unsigned integer, `mpshell` treats it as an RTT
trace file. The trace format is line oriented:

```
# comments and blank lines are ignored
rtt-trace-v1
loop_ms 5000
0    80
1000 140
2500 40
```

Data rows are `<time_ms> <rtt_ms>`. `time_ms` is elapsed time from the start of
the trace, must begin at `0`, and must be strictly increasing. The RTT value is
the full round-trip time in milliseconds; each unidirectional queue applies
`ceil(rtt_ms / 2)` as its propagation delay.

`loop_ms <period_ms>` is optional. When present, the RTT schedule repeats every
`period_ms`, which must be greater than the final sample time. Without `loop_ms`,
the final RTT sample remains active for the rest of the run.

Because packets are queued by computed release time rather than FIFO order, a
falling RTT can make later packets leave the delay queue before earlier packets.
