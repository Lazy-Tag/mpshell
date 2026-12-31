#!/usr/bin/env bash
# Standalone tests and unprivileged builds. No installation or network changes.
set -euo pipefail
src=$(cd "$(dirname "$0")" && pwd)
mode=${1:-test}
case "$mode" in
    test) ;;
    build) mkdir -p "${2:-build}"; out=$(cd "${2:-build}" && pwd) ;;
    *) echo "usage: $0 test | build [output_dir] [stock_source_dir]" >&2; exit 2 ;;
esac
stock=
if [[ -n ${3:-} ]]; then stock=$(cd "$3" && pwd); fi
tmp=$(mktemp -d "${TMPDIR:-/tmp}/mpshell.XXXXXXXX")
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
compiler=("${CXX:-c++}" -std=c++17 -O2 -pthread -I"$tmp")
"${compiler[@]}" -I"$src" "$src/tests/test.cc" "$src/link/rate_delay_queue.cc" \
    "$src/delay/delay_queue.cc" "$src/ezio.cc" -o check
./check
"${compiler[@]}" -I"$src" "$src/tests/aqm_test.cc" -o aqm_check
./aqm_check
if [[ $mode == test ]]; then exit 0; fi
[[ $(uname -s) == Linux ]] || { echo 'Linux required for TUN and namespaces' >&2; exit 1; }
printf '#define IP "%s"\n#define IPTABLES "%s"\n' "$(command -v ip)" "$(command -v iptables)" > config.h
protoc -I "$src/protobufs" --cpp_out=. "$src/protobufs/http_record.proto"
compile_shell() (
    cd "$1"
    name=$2
    shift 2
    "${compiler[@]}" -I. ezio.cc netdevice.cc timestamp.cc child_process.cc signalfd.cc \
        socket.cc address.cc system_runner.cc nat.cc util.cc dns_proxy.cc \
        get_address.cc poller.cc bytestream_queue.cc ferry.cc packetshell.cc mpshell.cc \
        "$@" -lrt -o "$tmp/$name"
    mv "$tmp/$name" "$out/$name"
    sha256sum "$out/$name"
)
compile_shell "$src" mpshell-svb delay/delay_queue.cc link/rate_delay_queue.cc
if [[ -n $stock ]]; then
    compile_shell "$stock" mpshell cell_queue.cc delay_queue.cc rate_delay_queue.cc
fi
