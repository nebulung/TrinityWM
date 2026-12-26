# SPDX-License-Identifier: GPL-2.0-or-later
# After a menu closes, the window under the pointer gets the next click, even
# if the mouse doesn't move.
B=$1 N=$2; . "$(dirname "$0")/nest.sh"
client one 3; echo map >&3; sleep .4; client two 4; echo map >&4; sleep .4; ctl windows
at() { ctl windows | grep "$1" | cut -f3 | sed 's/[^0-9-]\+/ /g'; }
buttons() { grep -c "ptr button" $R/$1.out; }
read -r ow oh ox oy <<<"$(at one)"; read -r tw th tx ty <<<"$(at two)"
# A spot near the outer corner of each window, clear of the other one.
if [ $tx -gt $ox ]; then ox=$((ox+15)) tx=$((tx+tw-15)); else ox=$((ox+ow-15)) tx=$((tx+15)); fi
if [ $ty -gt $oy ]; then oy=$((oy+40)) ty=$((ty+th-15)); else oy=$((oy+oh-15)) ty=$((ty+40)); fi
open() { xdotool mousemove $ox $oy; sleep .2; xdotool click 1; sleep .3; echo "menu 5 5" >&3; sleep .4; }
open; xdotool mousemove $tx $ty; sleep .3; n=$(buttons two)
xdotool click 1; sleep .4; echo "menu closed (want 1): $(grep -c "popup done" $R/one.out)"
echo "closing click reached the window (want 0): $(($(buttons two)-n))"
xdotool click 1; sleep .3; echo "second click, no movement (want 2): $(($(buttons two)-n))"
open; xdotool mousemove $tx $ty; sleep .3; n=$(buttons two)
echo unmenu >&3; sleep .4; xdotool click 1; sleep .3; echo "click after the app closed its menu (want 2): $(($(buttons two)-n))"
open; xdotool mousemove $tx $ty; sleep .3; n=$(buttons two)
xdotool click --repeat 2 --delay 0 1; sleep .4; echo "fast double click, second one arrives (want 2): $(($(buttons two)-n))"
tail -4 $R/two.out; echo quit >&3; echo quit >&4; sleep .3; finish
