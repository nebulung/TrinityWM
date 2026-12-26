# SPDX-License-Identifier: GPL-2.0-or-later
# B1: Ctrl+Alt+F1 to F12 get through a chain, a grab and a shortcut inhibitor.
# Set NOSHIM=1 to run without the stand-in session, as when really nested.
B=$1 N=$2
if [ -z "$NOSHIM" ]; then PRELOAD=$B/libvt_shim.so
	asan=$(ldd $B/trinitywm | awk '/libasan/{print $3}'); PRELOAD="${asan:+$asan }$PRELOAD"; fi
CONF=$(dirname "$0")/vt.conf; . "$(dirname "$0")/nest.sh"
k() { xdotool "$@"; sleep .2; }
new() { n=$(wc -l <$R/log); m=$(wc -l <$R/one.out); }
show() { echo "$1: $(tail -n +$((n+1)) $R/log | grep -E 'VT' | sed 's/.*\(VT-SHIM\|Can\)/\1/' | tr '\n' ';') app saw: $(tail -n +$((m+1)) $R/one.out | grep key | tr '\n' ';')"; new; }
# Xephyr acts on these keys itself unless told not to.
setxkbmap -option srvrkeys:none
xdotool mousemove 900 600
client one 3; echo map >&3; sleep .4; new
for i in 1 2 7 12; do k key ctrl+alt+F$i; show "F$i"; done
k key F5; show "plain F5 (app gets key 63)"
k key ctrl+x; k key ctrl+alt+F3; show "in a chain (want VT 3)"; k key b; show "then b (chain still finishes: app sees no 48)"
k key alt+m; k key ctrl+alt+F4; show "keyboard move (want VT 4)"; k key Escape; new
echo inhibit >&3; sleep .3; k key ctrl+alt+n; show "inhibited: Ctrl+Alt+N reaches the app (key 49)"
k key ctrl+alt+F6; show "inhibited (want VT 6)"
finish
