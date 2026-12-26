# SPDX-License-Identifier: GPL-2.0-or-later
# B2: drag and drop between windows, with the green square as the drag icon.
B=$1 N=$2; . "$(dirname "$0")/nest.sh"
k() { xdotool "$@"; sleep .2; }
declare -A p
mark() { echo "-- $1"; for w in one two; do n=$(wc -l <$R/$w.out); tail -n +$((${p[$w]:-0}+1)) $R/$w.out | grep -E "ptr [elb]|dnd|drag|kbd|key|disc" | sed "s/^/   $w: /"; p[$w]=$n; done; }
icon() { sleep .2; import -window root $R/$1.png; echo "   icon top left at: $(convert $R/$1.png txt:- | grep -m1 -i '#33CC33' | cut -d: -f1)"; }
go() { echo $2 >&$1; sleep .3; }
client one 3; go 3 map; client two 4; go 4 map; ctl windows | cut -f1-3
k mousemove 100 100; mark "over one"
go 3 baddrag; mark "wrong serial, no button (want cancelled)"
k mousedown 1; go 3 baddrag; mark "wrong serial, button held (want cancelled)"
go 3 drag; mark "drag begun"; icon a
k mousemove 200 150; k mousemove 450 150; mark "over two"; icon b
k mouseup 1; mark "dropped on two (want two: got one)"; icon c
k mousemove 455 155; k mousedown 1; k mouseup 1; k key a; mark "after: two has pointer and keyboard"
k mousemove 100 100; k mousedown 1; go 3 drag; k mousemove 460 560; icon d; k mouseup 1; mark "dropped on the desktop (want cancelled)"; icon e
k mousemove 100 100; k mousedown 1; go 3 drag; k key ctrl+alt+n; k mousemove 460 150; k mouseup 1; k key b; mark "focus changed by key during the drag: two gets key 48"
k mousemove 100 100; k mousedown 1; go 3 drag; ctl action Unfocus; k mouseup 1; k key d; mark "unfocused during the drag (want no key 32)"
ctl windows | cut -f1-3
k mousemove 100 100; k mousedown 1; go 3 drag; k mousemove 450 150; mark "again, over two"; go 4 quit; k mouseup 1; k key c; mark "target quit during the drag"
k mousemove 100 100; k mousedown 1; go 3 drag; k mousemove 450 500; go 3 quit; k mouseup 1; k mousemove 100 100; mark "source quit during the drag"; icon f
finish
