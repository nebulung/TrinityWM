# Window manager test scripts

The starting point for section C of `docs/fix-list.md`. These came out of
fixing section A. They print what happened, with the wanted result beside it in
some places; **they don't pass or fail by themselves yet**, so `meson test`
doesn't run them.

- `client.c`: a scripted Wayland client, built as `build/test_client`. It takes
  its title as an argument, reads commands on stdin and prints events. Commands:
  `map`, `draw`, `unmap`, `min`, `max`, `full`, `popup X Y`,
  `menu X Y` (a popup that grabs input), `sub X Y`,
  `repos X Y`, `geo X Y`, `inhibit` (ask for every shortcut), `drag` (with the
  button held), `baddrag` (with a wrong serial), `select` (own the
  primary selection), `badselect`, `quit`. A middle click pastes.
- `nest.sh`: starts Xephyr with TrinityWM inside. The other scripts source it.
- `reload.sh BUILD_DIR [opening]`: needs no display (headless wlroots).
- `vt-shim.c`: preloaded by `vt.sh`. It gives TrinityWM a stand-in session and
  logs the VT it asks for, so nothing is really switched.
- Every other script: `bash tests/wm/cycle.sh BUILD_DIR N`, where N is a free X
  display number, such as 44. Give each a different N to run several at once.
  They send real keys and clicks, but only to their own Xephyr.

They need Xephyr, xdotool and python3-xlib; some also need ImageMagick, and
`pointer-foot.sh` needs foot. Logs and screenshots go to a new directory in
`/tmp`, printed at the end.

With AddressSanitizer:

    meson setup /tmp/trinitywm-asan -Db_sanitize=address,undefined -Db_lundef=false
    ninja -C /tmp/trinitywm-asan
    bash tests/wm/cycle.sh /tmp/trinitywm-asan 44
