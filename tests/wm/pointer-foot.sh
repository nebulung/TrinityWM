# SPDX-License-Identifier: GPL-2.0-or-later
# A3 by eye: a selection in foot, dragged out of its window. Look at foot.png.
B=$1 N=$2; . "$(dirname "$0")/nest.sh"
k() { xdotool "$@"; sleep .2; }
XDG_CONFIG_HOME=$R foot -W 40x8 sh -c 'for i in 1 2 3 4 5 6; do echo "line $i abcdefghijklmnopqrstuvw"; done; sleep 60' >$R/foot 2>&1 &
sleep 1.2; IFS=$'\t' read id f geo rest < <(ctl windows | sed -n 2p); echo "$geo"; X0=${geo#*+}; Y0=${X0#*+}; X0=${X0%+*}; WW=${geo%%x*}; HH=${geo#*x}; HH=${HH%%+*}
k mousemove $((X0+30)) $((Y0+12)); k mousedown 1; k mousemove $((X0+60)) $((Y0+20)); import -window root $R/f1.png
k mousemove $((X0+100)) $((Y0+HH+120)); import -window root $R/f2.png
k mousemove $((X0+WW+150)) $((Y0+50)); k mouseup 1; k mousemove $((X0+80)) $((Y0+HH+90)); import -window root $R/f3.png
convert $R/f1.png $R/f2.png $R/f3.png -crop 560x420+0+0 +repage +append $R/foot.png; finish
