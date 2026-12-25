# TrinityWM

> **Warning: unfinished.** TrinityWM is under active development and is not
> ready for daily use. Expect missing features, rough edges and breaking
> changes. Don't rely on it as your only window manager yet.

A Wayland stacking window manager / compositor in the spirit of PekWM,
with Emerald-style PNG window frames and Openbox's stacking wisdom.
PekWM's soul, Emerald's glass, Openbox's wisdom.

Built on wlroots, GPL-2.0-or-later. PekWM, Emerald and Openbox source may
be studied and adapted under their GPL-2.0 licences, with credit. See
`TrinityWM.md` (the brief) and `HANDOFF.md` (current state).

## Build and run nested

    meson setup build
    ninja -C build
    ./build/trinitywm -s foot

Inside an X11 or Wayland session this opens in a window. Alt+Esc quits.
Lines starting with `input:` log each key and button press with the
modifiers held. Set `TRINITYWM_DEBUG=1` for wlroots' debug log.

## Credits

The compositor started from tinywl (wlroots 0.17.1), whose MIT notice is
kept at the top of `src/trinitywm.c`.

Credits and inspiration: PekWM, Emerald, and Openbox. TrinityWM is not
affiliated with the Trinity Desktop Environment.
