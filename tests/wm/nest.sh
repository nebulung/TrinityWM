# SPDX-License-Identifier: GPL-2.0-or-later
# Sourced with B=build dir, N=free X display number, CONF=settings file (optional).
# Starts Xephyr with TrinityWM inside it. Logs and screenshots go to $R.
R=$(mktemp -d "${TMPDIR:-/tmp}/trinitywm-test.XXXX"); chmod 700 $R
export XDG_RUNTIME_DIR=$R ASAN_OPTIONS=detect_leaks=0 WLR_RENDERER=pixman WLR_BACKENDS=x11; unset WAYLAND_DISPLAY TRINITYWM_SOCK
Xephyr :$N -screen 1100x800 -resizeable -ac -br -noreset >$R/xephyr 2>&1 & X=$!
for i in $(seq 50); do [ -S /tmp/.X11-unix/X$N ] && break; sleep .1; done
export DISPLAY=:$N; python3 -c "from Xlib import display; d=display.Display(); [d.intern_atom(a) for a in ('WM_PROTOCOLS','WM_DELETE_WINDOW','_NET_WM_NAME','UTF8_STRING','WM_CLASS','_VARIABLE_REFRESH')]; d.sync()"
${PRELOAD:+env LD_PRELOAD="$PRELOAD"} $B/trinitywm ${CONF:+-c "$CONF"} >$R/log 2>&1 & W=$!
for i in $(seq 50); do sock=$(ls $R/trinitywm.*.sock 2>/dev/null); [ -n "$sock" ] && break; sleep .1; done
export WAYLAND_DISPLAY=$(basename "$sock" .sock | sed 's/^trinitywm\.//')
ctl() { timeout 5 $B/trinitywm-ctl "$@"; }
client() { mkfifo $R/$1.in; $B/test_client $1 <$R/$1.in >$R/$1.out 2>&1 & eval "exec $2>$R/$1.in"; }
finish() { kill $W 2>/dev/null; wait $W; echo "compositor exit $?"; grep -m1 -A6 "ERROR: Addr" $R/log; grep -m3 "runtime error" $R/log; kill $X; wait $X 2>/dev/null; echo "logs in $R"; }
