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
#
# flock -o holds the lock in flock itself and closes it in the command, so
# nothing the command leaves behind keeps it: the Wine session that a compile
# starts stays about 90 seconds after the build ends, and with the lock's file
# descriptor it would make the next check wait that long. The script runs
# again under flock, and GOW_LOCK_HELD makes that run skip this block.
if [ "${GOW_LOCK_HELD:-}" != "$GOW_LOCK" ]; then
    export GOW_LOCK_HELD="$GOW_LOCK"
    flock -n -E 75 -o "$GOW_LOCK" true
    if [ $? -eq 75 ]; then
        echo "limit.sh: another check is running; waiting for it to finish" >&2
    fi
    exec flock -o "$GOW_LOCK" sh "$0" "$@"
fi
exec taskset -c "${GOW_CPUS:-0-1}" sh -c '
    n=$(nproc)
    if [ "$n" -gt "$0" ]; then
        echo "limit.sh: GOW_CPUS gives $n processors, the project may use $0" >&2
        exit 1
    fi
    exec nice -n 10 "$@"' "$MAX_CPUS" "$@"
