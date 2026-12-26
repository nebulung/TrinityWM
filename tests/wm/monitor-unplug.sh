# SPDX-License-Identifier: GPL-2.0-or-later
# A4: windows come back when their monitor is unplugged.
export WLR_X11_OUTPUTS=2 CONF="$(dirname "$0")/monitor2.conf"; B=$1 N=$2; . "$(dirname "$0")/nest.sh"
st() { echo "$1"; ctl windows | tail -n +2 | awk -F'\t' '{print "   " $5, $3, $4}'; }
xdotool mousemove 300 300; sleep .1; xdotool mousemove 500 400; sleep .2
client one 3; echo map >&3; sleep .2; client two 4; echo map >&4; sleep .2; client three 5; echo map >&5; sleep .3
echo max >&3; echo full >&4; echo min >&5; sleep .4; st "on the second monitor"
python3 - <<'P'
from Xlib import X, display, protocol
d=display.Display(); r=d.screen().root
a=d.intern_atom
ws=[(c,c.get_full_property(a('_NET_WM_NAME'),0)) for c in r.query_tree().children if c.get_geometry().width==1024]
w=max((c for c,p in ws), key=lambda c: c.id)
w.send_event(protocol.event.ClientMessage(window=w,client_type=a('WM_PROTOCOLS'),data=(32,[a('WM_DELETE_WINDOW'),0,0,0,0]))); d.flush(); d.sync()
import time; time.sleep(.3); print('X windows', [hex(c.id) for c in r.query_tree().children], 'sent to', hex(w.id), 'protocols', w.get_full_property(a('WM_PROTOCOLS'),0))
P
sleep .5; st "it is unplugged"; ctl action 'ForEach title=one { Unmaximize }; ForEach title=two { ToggleFullscreen }; ForEach iconified { Focus }'; sleep .4; st "restored"; finish; tail -4 $R/log
