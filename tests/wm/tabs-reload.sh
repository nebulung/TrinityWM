# SPDX-License-Identifier: GPL-2.0-or-later
# A6: a reload that groups windows keeps the focused one shown.
CONF=$(mktemp); B=$1 N=$2; . "$(dirname "$0")/nest.sh"
st() { echo "$1"; ctl windows | tail -n +2 | awk -F'\t' '{print "   " $5, $2, $3, $4}'; }
client a 3; echo map >&3; sleep .3; client b 4; echo map >&4; sleep .3; client c 5; echo map >&5; sleep .3; st start
echo 'Rules { "*" { ApplyOn = "New Reload" Group = "g" } }' > $CONF; ctl reload; sleep .4; st "reload grouped them: c still focused and shown"
xdotool mousemove 900 700 key a; sleep .2; for w in a b c; do echo "   $w got $(grep -c '^key 30 1' $R/$w.out)"; done; finish; rm $CONF
