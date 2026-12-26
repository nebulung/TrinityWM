# SPDX-License-Identifier: GPL-2.0-or-later
# Focus stays with a tab through Detach and Attach.
CONF="$(dirname "$0")/tabs.conf"; B=$1 N=$2; . "$(dirname "$0")/nest.sh"
st() { echo "$1"; ctl windows | tail -n +2 | awk -F'\t' '{print "   " $5, $2, $3, $4}'; }
client host 3; echo map >&3; sleep .3; client loud 4; echo map >&4; sleep .3; client third 5; echo map >&5; sleep .3; ctl action 'ForEach title=loud { Focus; Raise }' ; sleep .2; st "tabs host+loud, third apart; loud focused"
ctl action Detach; sleep .3; st "after Detach"; import -window root $R/a6d-$N.png
ctl action AttachClientInNextFrame; sleep .3; st "after Attach"; finish
