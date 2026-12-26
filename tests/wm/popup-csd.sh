# SPDX-License-Identifier: GPL-2.0-or-later
# A5: a menu of a window with its own shadow, near the bottom edge.
B=$1 N=$2; . "$(dirname "$0")/nest.sh"
client csd 3; echo map >&3; sleep .3; echo "geo 30 30" >&3; sleep .3
xdotool mousemove 100 100 keydown ctrl keydown alt; sleep .1; xdotool mousedown 1 mousemove 500 400; sleep .1; xdotool mousemove 1000 700; sleep .1; xdotool mouseup 1 keyup alt keyup ctrl; sleep .3
IFS=$'\t' read id f geo rest < <(ctl windows | sed -n 2p); Y=${geo##*+}; echo "window $geo"
echo "popup 100 60" >&3; sleep .4; echo "$(grep "popup at" $R/csd.out | tail -1); expected y $((768-Y-150)) if it slides"; import -window root $R/p4.png
finish
