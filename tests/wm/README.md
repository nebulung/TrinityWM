# Window manager tests

## Pass or fail: `test_wm.py`

`meson test -C build` runs these with the rest; `meson test -C build --suite wm`
runs only these. They need no display: TrinityWM runs headless, with its own
empty home directory, and none of your settings are read.

    python3 tests/wm/test_wm.py --list
    python3 tests/wm/test_wm.py build popup_edge

A test that fails prints the end of TrinityWM's log and keeps its directory in
`/tmp`. To add one, write a function with `@test()` above it; Meson finds it by
itself. Wait for things with `wait_for()`, never a sleep. `Client.send()`
returns once TrinityWM has handled the commands.

Headless wlroots has no pointer or keyboard, and its monitor can't change. Use
the scripts below for those.

## By eye: the nested scripts

These print what happened, with the wanted result beside it in some places.
**They don't pass or fail by themselves**, so `meson test` doesn't run them.

- `client.c`: a scripted Wayland client, built as `build/test_client`. It takes
  its title as an argument, reads commands on stdin and prints events. Commands:
  `map`, `draw`, `unmap`, `min`, `max`, `full`, `popup X Y`,
  `menu X Y` (a popup that grabs input), `unmenu` (close it), `sub X Y`,
  `repos X Y`, `geo X Y`, `inhibit` (ask for every shortcut), `drag` (with the
  button held), `baddrag` (with a wrong serial), `select` (own the
  primary selection), `badselect`, `sync` (wait until TrinityWM has
  handled everything so far), `quit`. A middle click pastes.
- `nest.sh`: starts Xephyr with TrinityWM inside. The other scripts source it.
- `vt-shim.c`: preloaded by `vt.sh`. It gives TrinityWM a stand-in session and
  logs the VT it asks for, so nothing is really switched.
- The other scripts: `bash tests/wm/cycle.sh BUILD_DIR N`, where N is a free X
  display number, such as 44. Give each a different N to run several at once.
  They send real keys and clicks, but only to their own Xephyr.

They need Xephyr, xdotool and python3-xlib; some also need ImageMagick, and
`pointer-foot.sh` needs foot. Logs and screenshots go to a new directory in
`/tmp`, printed at the end.

## With AddressSanitizer

    meson setup /tmp/trinitywm-asan -Db_sanitize=address,undefined -Db_lundef=false
    ninja -C /tmp/trinitywm-asan
    meson test -C /tmp/trinitywm-asan
    bash tests/wm/cycle.sh /tmp/trinitywm-asan 44
