# mpshell

`mpshell` is the multipath network emulator used by XPlayer
for trace-driven evaluation of Amphi.

This implementation builds upon
[mahimahi_mpshell](https://github.com/yangfurong/mahimahi_mpshell),
which is derived from the multipath extension of
[Mahimahi](https://github.com/ravinet/mahimahi).

We extend the original implementation to support time-varying
RTT replay and RTT-induced packet reordering, enabling
joint replay of dynamic bandwidth and RTT conditions on
Wi-Fi and cellular paths.

In Amphi, XPlayer runs over `mpshell` to reproduce the dynamic
network conditions observed in real-world short-video playback.

## Features

- Emulates concurrent Wi-Fi and cellular paths.
- Replays per-path uplink and downlink bandwidth traces.
- Supports both fixed path delay and time-varying RTT traces.
- Allows RTT traces to repeat periodically or hold the final RTT value.
- Preserves RTT-induced packet reordering by scheduling packets
  according to their computed release times.

## RTT Configuration

`mpshell` supports two RTT configuration modes.

### Fixed delay

If `cell_delay_or_rtt_trace` or `wifi_delay_or_rtt_trace`
is an unsigned integer, the value is interpreted as the
one-way propagation delay in milliseconds.

### Time-varying RTT trace

If the argument is a file path, `mpshell` interprets it
as a time-varying RTT trace.

Example:

```text
# comments and blank lines are ignored
rtt-trace-v1
loop_ms 5000
0    80
1000 140
2500 40
```
