# SPDX-License-Identifier: GPL-2.0-or-later
# Focusing a fullscreen window under another one used to crash.
B=$1 N=$2; . "$(dirname "$0")/nest.sh"
client game 3; echo map >&3; sleep .3; echo full >&3; sleep .3; client other 4; echo map >&4; sleep .4; ctl windows | cut -f2,4,5
ctl action 'ForEach title=game { Focus; Raise }'; sleep .3; echo "after focusing the fullscreen window:"; ctl windows | cut -f2,4,5; finish; grep Assert $R/log
