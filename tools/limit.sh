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
#             Commands run inside a limited command share its lock.
#
#   wsl -d gow-decomp --cd <repo> -- sh tools/limit.sh make
MAX_CPUS=4
export GOW_JOBS="${GOW_JOBS:-2}"
export GOW_LOCK="${GOW_LOCK:-/tmp/gow-decomp.lock}"
# A command started under limit.sh (a GPT subagent run, say) may call limit.sh
# again for each check. The outer call already holds the lock for all of them,
# so a nested call must not wait for it: GOW_LOCK_HELD names the lock file
# the outer call holds.
if [ "${GOW_LOCK_HELD:-}" != "$GOW_LOCK" ]; then
    exec 9>>"$GOW_LOCK"
    if ! flock -n 9; then
        echo "limit.sh: another check is running; waiting for it to finish" >&2
        flock 9
    fi
    export GOW_LOCK_HELD="$GOW_LOCK"
fi
exec taskset -c "${GOW_CPUS:-0-1}" sh -c '
    n=$(nproc)
    if [ "$n" -gt "$0" ]; then
        echo "limit.sh: GOW_CPUS gives $n processors, the project may use $0" >&2
        exit 1
    fi
    exec nice -n 10 "$@"' "$MAX_CPUS" "$@"
