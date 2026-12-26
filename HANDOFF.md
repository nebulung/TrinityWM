# TrinityWM handoff

Updated 2026-12-25, as the project pauses. For someone, or a fresh Claude chat,
with no memory of the earlier work. Read this first, then `docs/fix-list.md`.
`TrinityWM.md` is the original brief. Where it and this file disagree, this
file is newer.

## Where things stand

- Milestone 1 is done. Milestones 2 to 5 are mostly built; `README.md` lists
  what works.
- Fix list: section A (serious bugs) and section B (missing basics) are done.
- TrinityWM has only run nested in a window. It has never been tried on a real
  terminal (TTY).
- This repo, github.com/nebulung/TrinityWM, is the source of truth. The laptop
  clone is `~/Projects/TrinityWM`, on Linux Mint 22.3 in an X11 Cinnamon
  session, with wlroots 0.17.1 from the distribution.

## What's next, in order

1. **Known bug:** after a click outside an open menu closes it, a second click
   without moving the mouse doesn't reach the window under it. The pointer
   needs re-entering when a menu's grab ends.
2. **Fix list C:** automated tests for the window manager. Start from
   `tests/wm/`, whose scripts print results but don't pass or fail yet.
3. **Fix list D:** split `src/trinitywm.c` (4,760 lines). After C, so the tests
   catch mistakes.
4. **Fix list E:** outdated docs.
5. **Fix list F:** the TTY test. Agree the quit and recovery steps with the
   user first, and have SSH from another machine ready. Section B lists what to
   check there.
6. **Milestone 6:** workspaces, multiple monitors, layer-shell and
   foreign-toplevel. Then S (running as a login session, with XWayland), 7
   (menus and the Alt-Tab popup) and 8 (theme loaders). See
   `docs/feature-plan.md`. Whether the Alt-Tab popup moves up from 7 to 6 is
   for the user to decide.

## Build, test and run nested

    meson setup build
    ninja -C build
    meson test -C build
    ./build/trinitywm -s foot

`README.md` has the packages to install. Run it from its own terminal, not VS
Code's, and click into the window first. Nested, Mod is Ctrl+Alt. Mod+Shift+E
quits, and so does closing the window. `tests/wm/README.md` explains the window
manager scripts and AddressSanitizer.

## Code map

| File | What it holds |
|---|---|
| `src/trinitywm.c` | Window management, input, outputs, xdg-shell, decorations, startup |
| `src/view.h` | The window interface; XWayland would be a second implementation |
| `src/frame.c`, `src/parts.c` | The frame object and drawing its pictures |
| `src/theme.c` | Theme loader, and the plain built-in fallback theme |
| `src/conf.c`, `src/settings.c` | The shared parser, and the settings |
| `src/action.c` | Action lists for keys, mouse, rules and `trinitywm-ctl` |
| `src/rules.c` | Per-app rules |
| `src/place.c`, `src/snap.c` | Placing new windows, and snapping |
| `src/popup.c` | The key chain popup |
| `src/ctl.c` | The `trinitywm-ctl` control socket |

## Other files

| File | What it is |
|---|---|
| `TrinityWM.md` | The brief. The user's own: don't change it unasked |
| `CLAUDE.md` | Working rules: keep chats short |
| `docs/feature-plan.md`, `docs/feature-plan-decisions.md` | The full plan, approved, and the user's decisions |
| `config/trinitywm.conf` | The settings format, with the defaults |
| `config/quirks.conf` | Rules for apps that misbehave, read after the user's own |
| `docs/theme-reference.conf` | The theme format, explained key by key |
| `themes/smoke/` | The default and only theme, with its `make-art.py` |
| `docs/research/` | Notes on how PekWM, Openbox and Emerald behave |
| `Emerald Theme/` | Inspiration, on the Windows computer only. Never commit or bundle: no licence found |

## Decided

- **Name:** always "TrinityWM", never shortened to "Trinity".
- **Formats:** settings and themes both use `Section { Key = "value" }`, read by
  one parser. The comments in the files are the specification. Ask the user
  before changing either format.
- **Errors:** a mistake in a file logs a warning and falls back. On reload, a
  file with a mistake changes nothing. No file may crash TrinityWM.
- **Everything TrinityWM draws must be skinnable.**
- **Workspaces** are shared across all monitors.
- **Bar:** a separate layer-shell program, not part of the window manager.
- **Licence:** GPL-2.0-or-later. Adapt code only from files whose own header
  allows "or later", keep their notices and mark changes. PekWM is GPL-2.0
  only: take ideas from it, never code. Our files carry
  `SPDX-License-Identifier: GPL-2.0-or-later`. Keep tinywl's MIT notice at the
  top of `src/trinitywm.c`.
- **wlroots:** 0.17 exactly. Check calls against the installed headers.
- **Working:** small commits that each build and run. Commit or push only when
  the user asks.

## Message to start the next chat with

> Run git pull. Read HANDOFF.md and docs/fix-list.md, then do the next
> unfinished item. Test it, commit it, mark it done in the fix list, and stop.
