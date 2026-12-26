# SPDX-License-Identifier: GPL-2.0-or-later
# B4: the Keyboard section, and reloading it. The app prints the keymap it is
# given and what each key types.
B=$1 N=$2; CONF=$(mktemp "${TMPDIR:-/tmp}/trinitywm-keyboard.XXXX")
export XKB_DEFAULT_LAYOUT=de
echo 'Keyboard { Layout = "nowhere" }' >$CONF; . "$(dirname "$0")/nest.sh"
k() { xdotool "$@"; sleep .2; }
n=0; mark() { echo "-- $1"; tail -n +$((n+1)) $R/one.out | grep -E "keymap|repeat|key" | sed 's/^/   /'; n=$(wc -l <$R/one.out); grep -E "ERROR.*(layout|Reconf|Repeat)" $R/log | tail -n +$((e+1)) | sed 's/.*\(trinitywm-keyboard\)[^:]*/   log: \1/'; e=$(grep -cE "ERROR.*(layout|Reconf|Repeat)" $R/log); }; e=0
load() { echo "$1" >$CONF; ctl reload | sed 's/^/   ctl: /'; sleep .3; }
xdotool mousemove 900 600
client one 3; echo map >&3; sleep .4; k key z; mark "started with a layout that doesn't exist (want a warning and XKB_DEFAULT_LAYOUT: de, z types y)"
load ""; k key z; mark "no section, same layout (want no new keymap)"
load 'Keyboard { Layout = "fr" RepeatRate = "40" RepeatDelay = "300" }'; k key q; mark "fr (want q types a)"
load 'Keyboard { Layout = "nowhere" RepeatRate = "10" }'; k key q; mark "bad layout (want a warning, still fr and 40)"
load 'Keyboard { Layout = "us" Variant = "bogus" }'; k key q; mark "bad variant (want a warning, still fr)"
k key Caps_Lock; load 'Keyboard { Layout = "us" }'; k key q; k key Caps_Lock; mark "us with Caps Lock on (want Q)"
k keydown q; load 'Keyboard { Layout = "us,ru" Options = "grp:alt_shift_toggle" }'; k keyup q; k key q; mark "us,ru while q is held"
load 'Keyboard { Layout = "fr" }'; k key ctrl+alt+n; k key ctrl+alt+q; sleep .3; mark "fr: Ctrl+Alt+A key; nothing closes"; ctl windows | cut -f1-3
load 'Keyboard { Layout = "us" RepeatRate = "0" }'; mark "no repeat"
finish; rm -f $CONF
