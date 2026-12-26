# SPDX-License-Identifier: GPL-2.0-or-later
# A6: windows opening as tabs: focus and their own rules.
CONF="$(dirname "$0")/tabs.conf"; B=$1 N=$2; . "$(dirname "$0")/nest.sh"
st() { echo "$1"; ctl windows | tail -n +2 | awk -F'\t' '{print "   " $5, $2, $3, $4}'; }
xdotool mousemove 900 700
client host 3; echo map >&3; sleep .3; client quiet 4; echo map >&4; sleep .4; st "quiet (Focus=no) joined host: host should be the shown tab"
import -window root $R/a6-$N-1.png; xdotool key a; sleep .2; echo "   key went to: host $(grep -c '^key 30 1' $R/host.out), quiet $(grep -c '^key 30 1' $R/quiet.out)"
echo max >&4; sleep .3; st "quiet asked to maximise: denied by CfgDeny"
ctl action 'ActivateClientRel 1'; sleep .3; st "quiet shown"; import -window root $R/a6-$N-2.png; ctl action Close; sleep .3; st "Close on quiet: disallowed"
client loud 5; echo map >&5; sleep .4; st "loud joined with focus"
ctl action 'ForEach { Detach }'; sleep .3; ctl action 'ForEach title=host { Focus; ToggleTagged }'; sleep .2
client other 6; echo map >&6; sleep .4; st "other joined the tagged frame"; import -window root $R/a6-$N-3.png
echo max >&6; sleep .3; ctl action 'ForEach title=other { Close }'; sleep .3; st "other: maximise and Close refused"
finish; grep -i "warn\|mistake\|line " $R/log | head
