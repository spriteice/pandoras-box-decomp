#!/bin/sh
# Runs a command inside the gow-decomp WSL distro on this project's share of
# the PC's processors, one command at a time, without touching the global WSL
# settings (other projects share the WSL VM).
#
#   GOW_CPUS  processors to run on (default 0-1: the byte match's two cores).
#             Other work may widen it to four, never more: GOW_CPUS=0-3.
#   GOW_JOBS  parallel jobs for make (default 2)
#   GOW_LOCK  lock file (default /tmp/gow-decomp.lock). Local checks never run
#             at the same time: a second command waits for the first to end.
#
#   wsl -d gow-decomp --cd <repo> -- sh tools/limit.sh make
MAX_CPUS=4
export GOW_JOBS="${GOW_JOBS:-2}"
export GOW_LOCK="${GOW_LOCK:-/tmp/gow-decomp.lock}"
exec 9>>"$GOW_LOCK"
if ! flock -n 9; then
    echo "limit.sh: another check is running; waiting for it to finish" >&2
    flock 9
fi
exec taskset -c "${GOW_CPUS:-0-1}" sh -c '
    n=$(nproc)
    if [ "$n" -gt "$0" ]; then
        echo "limit.sh: GOW_CPUS gives $n processors, the project may use $0" >&2
        exit 1
    fi
    exec nice -n 10 "$@"' "$MAX_CPUS" "$@"
