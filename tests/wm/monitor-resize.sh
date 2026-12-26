# SPDX-License-Identifier: GPL-2.0-or-later
# A4: windows refit when the monitor changes size.
B=$1 N=$2; . "$(dirname "$0")/nest.sh"
st() { echo "$1"; ctl windows | tail -n +2 | awk -F'\t' '{print "   " $5, $3, $4}'; }
OUT=$(xdotool search --name '.*' | while read w; do xdotool getwindowgeometry $w | grep -q 1024x768 && echo $w; done | tail -1)
echo "output window $OUT"; rs() { xdotool windowsize $OUT $1 $2; sleep .5; }
client one 3; echo map >&3; sleep .2; client two 4; echo map >&4; sleep .2; client three 5; echo map >&5; sleep .2; client four 6; echo map >&6; sleep .4
st "start"; for c in "max >&3" "full >&4" "max >&6" "min >&6" "min >&5"; do eval "echo $c"; sleep .3; done; st "one max, two full, four max+min, three min"
rs 700 400; st "700x400"; rs 900 600; st "900x600"
rs 330 260; st "330x260"
ctl action 'ForEach title=one { Unmaximize }; ForEach title=two { ToggleFullscreen }; ForEach iconified { Focus }' ; sleep .4; st "restored"; ctl action 'ForEach title=four { Unmaximize }'; sleep .3; st "four unmaximised"
finish
