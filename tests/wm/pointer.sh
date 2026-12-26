# SPDX-License-Identifier: GPL-2.0-or-later
# A3: a held button keeps the pointer with the window it was pressed in.
B=$1 N=$2; . "$(dirname "$0")/nest.sh"
k() { xdotool "$@"; sleep .15; }
mark() { echo "-- $1"; for w in one two; do n=$(wc -l <$R/$w.out); tail -n +$((${p[$w]:-0}+1)) $R/$w.out | grep -E "ptr|did" | sed "s/^/   $w: /"; p[$w]=$n; done; }
declare -A p
client one 3; echo map >&3; sleep .3; client two 4; echo map >&4; sleep .4; ctl windows | cut -f1-3
k mousemove 100 100; mark "over one"
k mousedown 1; k mousemove 200 150; mark "press, move inside"
k mousemove 340 150; mark "gap between windows"; k mousemove 450 150; mark "over two"; k mousemove 450 500; mark "over desktop"
k mousedown 3; k mouseup 1; k mousemove 460 510; mark "right pressed, left released, moved"
k mouseup 3; mark "all released"; k mousemove 450 150; mark "over two after"
k mousemove 100 100; k mousedown 1; k mousemove 340 400; echo quit >&3; sleep .3; k mousemove 450 160; k mouseup 1; k mousemove 455 165; mark "one destroyed while held"
finish
