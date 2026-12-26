# SPDX-License-Identifier: GPL-2.0-or-later
# A5: menus, submenus and moved menus stay on the monitor.
B=$1 N=$2; . "$(dirname "$0")/nest.sh"
client one 3; echo map >&3; sleep .4; ctl windows | cut -f3
g() { grep "popup at" $R/one.out | tail -1; }
echo "popup 100 100" >&3; sleep .4; echo "roomy: $(g)"; echo "repos 290 190" >&3; sleep .4; echo "repositioned, still room: $(g)"
xdotool mousemove 100 30 keydown ctrl keydown alt; sleep .1; xdotool mousedown 1 mousemove 500 400; sleep .1; xdotool mousemove 1000 700; sleep .1; xdotool mouseup 1 keyup alt keyup ctrl; sleep .3; ctl windows | cut -f3
echo "repos 100 100" >&3; sleep .4; echo "repositioned near the corner: $(g)"; import -window root $R/p.png
echo quit >&3; sleep .2; client two 4; echo map >&4; sleep .3; echo max >&4; sleep .3; echo "popup 950 650" >&4; sleep .4; ctl windows | cut -f3; echo "new popup near the corner: $(grep "popup at" $R/two.out | tail -1)"
import -window root $R/p2.png; echo "sub 190 100" >&4; sleep .4; echo "submenu: $(grep "popup at" $R/two.out | tail -1)"; import -window root $R/p3.png
client csd 5; echo map >&5; sleep .3; echo "geo 30 30" >&5; sleep .2; ctl windows | sed -n 2p | cut -f3; xdotool keydown ctrl keydown alt mousemove 100 100; ctl action 'ForEach title=csd { Raise }' >/dev/null; xdotool keyup alt keyup ctrl
echo "popup 200 130" >&5; sleep .3; echo "csd popup: $(grep "popup at" $R/csd.out | tail -1)"; echo quit >&5; echo quit >&4; sleep .3; ctl windows; finish
