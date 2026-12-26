# SPDX-License-Identifier: GPL-2.0-or-later
# B3: select in one window, middle-click in another. Then the same in foot.
B=$1 N=$2; . "$(dirname "$0")/nest.sh"
k() { xdotool "$@"; sleep .2; }
declare -A p
mark() { echo "-- $1"; for w in one two; do n=$(wc -l <$R/$w.out); tail -n +$((${p[$w]:-0}+1)) $R/$w.out | grep -E "ptr b|kbd|prim|paste|select|popup|key" | sed "s/^/   $w: /"; p[$w]=$n; done; }
go() { echo $2 >&$1; sleep .3; }
client one 3; go 3 map; client two 4; go 4 map
k mousemove 100 100; k click 1; go 3 select; mark "one selected"
k mousemove 450 150; k click 2; mark "middle click on two, unfocused (want one)"
k click 2; mark "again, now focused (want one)"
go 4 badselect; k click 2; mark "two selects with a wrong serial (want refused, still one)"
k click 1; go 4 select; k mousemove 100 100; k click 2; mark "two selects, paste in one (want two)"
k mousemove 450 150; k click 1; go 4 "menu 20 20"; mark "two opens a menu"
k mousemove 100 100; k click 1; k key a; mark "click on one: the menu closes and one has the keyboard (key 30)"; ctl windows | cut -f1-3
go 4 quit; k mousemove 101 101; k click 2; mark "owner gone (want nothing)"
go 3 quit
foot -o main.initial-window-size-pixels=400x300 -T footA sh -c 'printf "HELLO_PRIMARY\n"; cat' 2>/dev/null & sleep .7
foot -o main.initial-window-size-pixels=400x300 -T footB sh -c "stty -echo; cat > $R/typed" 2>/dev/null & sleep .7
ctl windows | cut -f1-3,6
set -- $(ctl windows | awk -F'\t' '$6=="footA"{print $3}' | tr 'x+' '  '); ax=$3 ay=$4
set -- $(ctl windows | awk -F'\t' '$6=="footB"{print $3}' | tr 'x+' '  '); bx=$3 by=$4
k mousemove $((ax+30)) $((ay+12)); k click --repeat 2 --delay 60 1; sleep .4
k mousemove $((bx+100)) $((by+200)); k click 2; sleep .3; k key Return; sleep .3
echo "foot, unfocused: pasted \"$(cat $R/typed)\" (want HELLO_PRIMARY)"
finish
