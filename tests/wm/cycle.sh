# SPDX-License-Identifier: GPL-2.0-or-later
# A2: Alt+Tab and Mod+N/P, with minimised windows and changes mid-cycle.
B=$1 N=$2; . "$(dirname "$0")/nest.sh"
st() { echo "$1: $(ctl windows | tail -n +2 | awk -F'\t' '{printf "%s%s%s  ", $5, ($2=="focused"?"*":""), ($4 ~ /iconified/ ? "(min)":"")}')"; }
k() { xdotool "$@"; sleep .15; }
xdotool mousemove 900 600
client one 3; echo map >&3; sleep .3; client two 4; echo map >&4; sleep .3; client three 5; echo map >&5; sleep .4
st start; k key alt+Tab; st "tap (want two* three one)"; k key alt+Tab; st "tap (want three* two one)"
k keydown alt; k key Tab; k key Tab; st "held 2 steps, mid"; k keyup alt; st "released (want one* three two)"
echo min >&3; sleep .3; st "one minimised itself (want three* two one(min))"
k key ctrl+alt+p; st "Ctrl+Alt+P (want one* three two)"
echo min >&3; sleep .3
k keydown alt; k key Tab; st "mid at two"; k key Tab; st "mid at one, shown"; k key Tab; st "wrapped to three, one hidden again"; k key shift+Tab; st "back to one"; k key shift+Tab; st "back to two"; k keyup alt; st "released (want two* three one(min))"
echo min >&4; sleep .3; echo min >&5; sleep .3; st "all minimised"; k key ctrl+alt+n; st "Ctrl+Alt+N brings one back"
k key alt+Tab; k key alt+Tab; k keydown alt; k key Tab; k key Tab; st "mid"; echo unmap >&3; sleep .3; st "one closed mid-cycle"; k key Tab; k keyup alt; st "after"
k keydown alt; k key Tab; echo min >&4; sleep .3; echo min >&5; sleep .3; k key Tab; ctl reload; k keyup alt; st "min+reload mid-cycle"
ctl action "NextWindow"; st "ctl"; ctl action "PreviousWindow; Iconify"; st "ctl, then Iconify"
finish
