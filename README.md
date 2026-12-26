# TrinityWM

> **Warning: unfinished.** TrinityWM is under active development and is not
> ready for daily use. Expect missing features, rough edges and breaking
> changes. Don't rely on it as your only window manager yet.

A Wayland stacking window manager / compositor in the spirit of PekWM,
with Emerald-style PNG window frames and Openbox's stacking wisdom.
PekWM's soul, Emerald's glass, Openbox's wisdom.

Built on wlroots, GPL-2.0-or-later. PekWM, Emerald and Openbox source may
be studied freely. Code is adapted only from files whose licence header
allows "or later", keeping their notices and marking changes. See
`TrinityWM.md` (the brief) and `HANDOFF.md` (current state).

## What works (milestone one)

- Runs nested in a window inside an X11 or Wayland desktop.
- Open, move, resize, focus, raise and close windows. Apps' size limits are
  respected.
- Server-side frames through xdg-decoration and KDE's older
  server-decoration protocol. An app that draws its own titlebar gets no
  frame from TrinityWM, so it never has two.
- Frames are PNG pictures with real transparency, cut nine-slice style so
  corners never stretch, with separate focused and unfocused looks.
- Title text in the theme's font, shortened with "..." and updated live.
- Clicks follow the artwork: faint or clear parts of a frame let clicks
  through to the window below. The titlebar, the buttons and the
  resize zones always catch them.
- Close, Maximize, Minimize, Shade, Menu, Sticky and Above buttons, each
  with hover, pressed, unfocused and toggled pictures, or one strip.
  Releasing outside a button cancels.
- Tabs, as in PekWM: a frame holds several windows, which share its place
  and state. Mark and attach, tag a frame to catch new windows, drag tabs
  between frames with the middle button, detach or split.
- Per-app rules matched on app_id and title, with regexes: size and place,
  maximise, shade, iconify, layer, decorations, focus, and groups that
  open as tabs. Every matching rule applies, later ones on top.
- New windows open where a placement list says, such as
  "CenteredOnParent Smart": Smart finds the spot that covers the least.
- Moved and resized windows snap to screen edges and to each other, with
  separate attract and resist distances.
- Move and Resize also work from the keyboard, with the arrow keys. During
  any move or resize, Esc puts the window back and Enter keeps it.
- Drag and drop between apps, with the app's drag icon, and middle-click
  paste of selected text.
- Keyboard layout, variant, options and repeat, in the `Keyboard` section.
  A layout key left out uses its `XKB_DEFAULT_*` variable.
- Shortcuts, Mod+drag, the terminal and the theme are set in
  `~/.config/trinitywm/trinitywm.conf` (see `config/trinitywm.conf`).
- Themes are folders with a `theme.conf` and PNGs. A missing or broken
  file logs a warning and falls back; it never crashes TrinityWM.

Milestone two:
- Config files gain `//` and `/* */` comments, `$variables`, `INCLUDE`,
  and `Define`/`@name` templates. The system `trinitywm.conf` is read
  first, so your own file holds only your changes.
- Bindings run action lists, such as `"Raise; Execute foot"`.
- Reload with the Reconfigure action, `kill -HUP`, or
  `trinitywm-ctl reload`. A file with a mistake changes nothing.
- `trinitywm-ctl` runs actions, lists windows and reloads:
  `trinitywm-ctl action "Close"`, `trinitywm-ctl windows`.

Milestone three, in progress:
- Keys written the Openbox way (`W-S-a`), as `Mod+Shift+A`, or PekWM's
  `"Mod4 Shift a"`.
- Key chains such as `C-x` then `b`, nested without limit. A chroot chain
  is a mode that stays until you leave it. After a second, a themeable
  popup shows the keys typed so far.
- Mouse bindings by context (Titlebar, Client, Frame, Root, each edge,
  corner and button) and event (Press, Release, Click, DoubleClick, Drag,
  Enter, Leave). Unbound corners fall back to edges, buttons to the
  titlebar. Focus follows the mouse with `Frame { Enter { Any = "Focus" } }`.
- `If` and `ForEach` in action lists, for run-or-raise and the like.
- Maximise (both ways or one), iconify, shade, fullscreen, and layers
  for always on top or below. Double-click a titlebar to maximise.

## Dependencies

Linux Mint 22 / Ubuntu 24.04, with wlroots 0.17.1 from the distribution:

    sudo apt install meson ninja-build pkg-config libwlroots-dev \
        libwayland-dev wayland-protocols libxkbcommon-dev \
        libcairo2-dev libpango1.0-dev libdrm-dev

Tested with wlroots 0.17.1, Cairo 1.18.0, Pango 1.52.1 and Meson 1.3.2.
TrinityWM needs wlroots 0.17 exactly: the wlroots API changes between
releases.

To run it you also want a Wayland terminal. `foot` is the default:

    sudo apt install foot

Redrawing the example theme's pictures needs Pillow (`python3-pil`).

## Build and run nested

    meson setup build
    ninja -C build
    meson test -C build
    ./build/trinitywm -s foot

Inside an X11 or Wayland session this opens in a window. Click into it
first. Run it from its own terminal rather than an editor's.

Nested, Mod is Ctrl+Alt, because Cinnamon takes Alt+drag and Super:

| Keys | Does |
|---|---|
| Mod+Return | open a terminal |
| Mod+Q | close the focused window |
| Mod+Shift+E | quit TrinityWM |
| Alt+Tab or Mod+N | next window, minimised ones included; add Shift to Alt+Tab, or use Mod+P, to go back |
| Mod+left-drag | move a window |
| Mod+right-drag | resize a window from the nearest corner |

On a real terminal (not nested), Ctrl+Alt+F1 to F12 switch to that virtual
terminal, whatever has the keyboard. This is new and not yet tried on one.

Or drag a window by its titlebar, resize it from its edges, and close it
with its Close button. Closing the nested window also quits.

Options: `-c FILE` reads another settings file, `-s COMMAND` runs a
command at startup. Set `TRINITYWM_DEBUG=1` for wlroots' debug log.

`build/trinitywm-ctl help` lists what it can do. From outside the nested
window it finds TrinityWM by itself when only one is running.

`ninja -C build install` installs the program, `trinitywm-ctl`, the
system settings file and the Smoke theme
under the Meson prefix (`/usr/local` by default).

## Themes

TrinityWM looks for the theme named in the settings (`Theme = "..."`) in
`~/.config/trinitywm/themes/<name>/`, then in this source tree's `themes/`
folder, then in the installed themes. `docs/theme-reference.conf`
explains every key. Copy that folder, rename it, change its pictures or
numbers, and restart TrinityWM to see the change.

One theme is included: Smoke, a plain sheet of dark glass and the default.
Its pictures are drawn by the `make-art.py` in its folder.

## Credits

The compositor started from tinywl (wlroots 0.17.1), whose MIT notice is
kept at the top of `src/trinitywm.c`.

Credits and inspiration: PekWM, Emerald, and Openbox. TrinityWM is not
affiliated with the Trinity Desktop Environment.
