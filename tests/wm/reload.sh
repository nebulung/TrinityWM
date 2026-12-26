# SPDX-License-Identifier: GPL-2.0-or-later
# A1: reload with a hidden or still-opening window. Headless.
# Usage: reload.sh BUILD_DIR [opening]
B=$1; R=$(mktemp -d "${TMPDIR:-/tmp}/trinitywm-test.XXXX"); chmod 700 $R
export XDG_RUNTIME_DIR=$R; unset DISPLAY WAYLAND_DISPLAY TRINITYWM_SOCK
export ASAN_OPTIONS=detect_leaks=0 WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1
$B/trinitywm >$R/log 2>&1 & W=$!
for i in $(seq 50); do sock=$(ls $R/trinitywm.*.sock 2>/dev/null); [ -n "$sock" ] && break; sleep .1; done
export WAYLAND_DISPLAY=$(basename $sock .sock | sed 's/^trinitywm\.//')
mkfifo $R/in; $B/test_client one <$R/in >$R/out 2>&1 & C=$!; exec 3>$R/in
ctl() { timeout 5 $B/trinitywm-ctl "$@"; echo "  [$* -> $?]"; }
if [ "$2" = opening ]; then echo unmap >&3; sleep .3; ctl reload; echo draw >&3; sleep .5; ctl windows
else echo map >&3; sleep .5; ctl windows; echo unmap >&3; sleep .3; ctl reload; echo map >&3; sleep .5; ctl windows; fi
kill -0 $W 2>/dev/null && { kill $W; wait $W; echo "compositor exit $?"; } || echo "compositor DIED"
exec 3>&-; grep -m1 -A14 "ERROR: Addr" $R/log; grep -m3 "runtime error" $R/log; tail -3 $R/out; echo "logs in $R"
