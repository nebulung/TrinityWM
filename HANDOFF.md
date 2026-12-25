# TrinityWM handoff

Written 2026-12-24 on Windows, for a fresh Claude chat on the Linux Mint
laptop. Read `TrinityWM.md` (the brief) first, then this. The brief still
applies in full; this file records what has been decided since.

## Where things stand

The design for milestone one is approved. This repo (github.com/nebulung/TrinityWM) is the source of truth; the
laptop clone is `~/Projects/TrinityWM` on Mint 22.3, X11 session. Commit 1
below is done.
Mint offers `libwlroots-dev` 0.17.1, so wlroots is not built from source.
Commits 2 to 12 are done: milestone one is built and passes the brief's
"Done when" list when run nested (checked 2026-12-25). Code map:
`src/trinitywm.c` (window management, input, xdg-shell, decoration
protocols), `src/view.h` (the window interface; XWayland would be a second
implementation), `src/frame.c` (the frame object: drawing, hit testing,
Close button), `src/theme.c` (theme.conf loader and the plain built-in
theme), `src/settings.c` and `src/conf.c`. `meson test -C build` runs the
conf, settings and theme tests. Nested, Mod is NestedModifier (Ctrl+Alt).
The default theme is now Smoke (`themes/smoke`), which is simpler; Reliquary
stays as a second theme. Next: the TTY smoke test (agree quit/recovery steps first).
tinywl at tag 0.17.1 is MIT (the wlroots LICENSE; tinywl.c has no header of
its own), so keep that notice when deriving from it.

| File | What it is | Status |
|---|---|---|
| `TrinityWM.md` | The brief | The user's own; don't change it unasked |
| `CLAUDE.md` | Working rules: keep chats short | Applies on the laptop too |
| `config/trinitywm.conf` | The settings format, with the defaults | Approved |
| `themes/reliquary/theme.conf` | The theme format, explained key by key | Approved |
| `themes/smoke/` | The default theme, with its `make-art.py` | Added 2026-12-25 |
| `themes/reliquary/make-art.py` | Draws the theme's six PNGs (needs Pillow) | Works; matches the preview |
| `theme-preview/index.html` | Preview of three looks and the bar; open in a browser | Reference only |
| `Emerald Theme/` | "A New Hope" by jurialmunkey, for inspiration | Never commit or bundle: no licence found |

## Decided

- **Look:** Smoke, a plain sheet of dark glass whose only colour is the Close
  button, is the default. Reliquary, black iron with a strip of stained glass,
  is kept as a second theme.
- **Formats:** both files use `Section { Key = "value" }`, so one parser reads
  both. The comments in the two files are the specification. Ask the user
  before changing either format.
- **Errors:** a bad line logs a warning with its line number and is skipped.
  Missing keys use defaults. Nothing in either file may crash TrinityWM.
- **Extras the user approved beyond the brief:** the `Mouse` section
  (Mod+drag to move or resize) and the `Exec` action.
- **`Width = "Title"`** in the theme's `Titlebar` section fits the titlebar
  pictures to the title text. Reliquary doesn't use it, so test it separately.
- **Bar:** a separate layer-shell program in milestone two, not part of the
  window manager. The commented-out `Bar` section in `theme.conf` is a sketch
  for it, and its pictures don't exist yet.
- **Nested Mod key:** `Ctrl+Alt`. Tested in Cinnamon: Ctrl+Alt with Q, E and
  Return reached TrinityWM. Alt+drag was taken by Cinnamon. Super opened
  Cinnamon's menu. Ctrl+Alt+drag is still untested: check it when Mod+drag is
  added.

## Still open: ask, don't assume

- **Licence:** GPL-2.0-or-later, decided 2026-12-25. PekWM/Openbox/Emerald source may be studied and adapted; keep copyright notices, mark changes. Only adapt code whose own header allows "or later". Our files carry `SPDX-License-Identifier: GPL-2.0-or-later`. Supersedes the brief's earlier independent-implementation wording.
- **Test apps:** `foot` is installed and runs nested. Don't rely on Mint's usual terminal: it may draw its own titlebar,
  or open in Cinnamon instead of inside TrinityWM.
- **Title shadow:** the preview draws a soft dark shadow behind the title text.
  `theme.conf` has no key for it. Raise it when title text is working.

## First steps on the laptop

1. Look up the Mint version and the wlroots package. These only read:

   ```
   cat /etc/os-release
   apt-cache policy libwlroots-dev
   apt-cache search wlroots
   echo "$XDG_SESSION_TYPE"
   ```

   From looking it up on Windows: Mint 22 should offer wlroots 0.17, which is
   new enough. Mint 21 offers 0.15, which is too old; in that case stop and
   explain the options, as the brief says.
2. Get tinywl from the wlroots release tag that matches the package, and check
   its licence.
3. Tell the user which packages are needed and why, before installing any.
4. Show the commit list below, corrected for what you found, and wait for the
   user's go-ahead before writing code.

Mod-key test: done, Ctrl+Alt chosen (see Decided). Start nested test runs
from their own terminal, not VS Code's, and click into the window first.
Alt+Esc doesn't quit there (Cinnamon uses it), so close the window instead.

## Proposed commits (not yet approved)

Each one should build and run.

1. Repository setup: README with credits to PekWM, Emerald and Openbox, the
   design files, and a `.gitignore` that covers `Emerald Theme/`.
2. A minimal compositor in the shape of tinywl, built with Meson, running in a
   window inside Cinnamon.
3. Windows open, focus, raise and close; size limits set by apps are respected.
4. The shared parser, with small tests that include broken files.
5. Read `trinitywm.conf`: shortcuts, Mod+drag, terminal. Settle the nested key.
6. Server-side decorations through xdg-decoration, plus the older KDE protocol
   if available. A plain built-in frame, and never two titlebars.
7. Load `theme.conf` and its PNGs into one theme object, with fallbacks.
8. Draw the nine-piece frame with real transparency, focused and unfocused.
9. Title text: font, alignment, shortening, live updates, `Width = "Title"`.
10. Clicks that follow the artwork: click-through, titlebar drag, resize zones.
11. Close button: hover, pressed, and cancel when released outside.
12. Go through "Done when" in the brief and finish the README.

## Message to start the new chat with

> Read TrinityWM.md and HANDOFF.md. Do the first steps in the handoff, then
> show me the plan and wait for my go-ahead.
