# Fix list: before milestone 6

Written 2026-12-26 from reading the code at 77185b3. **Nothing here has been
reproduced:** the review PC can't build TrinityWM. For each bug, reproduce it
first, then fix it. If one turns out not to be real, say so and strike it out.

One commit per item. Each must build, pass `meson test -C build` and run
nested. Functions are named rather than line numbers, as lines will move.
Check wlroots calls against the installed 0.17.1 headers.

## A. Bugs, in this order

**Done 2026-12-25.** All six were real, and each was reproduced before it was
fixed. `NextWindow` and `PreviousWindow` are on Alt+Tab and Alt+Shift+Tab, and
on Mod+N and Mod+P, which also work nested (the user's choice). Two bugs not
listed here were found and fixed on the way:

- A fullscreen window getting focus back crashed TrinityWM.
- After Detach or AttachClientInNextFrame, no window counted as focused.

### 1. Reload can use a freed theme
- **Where:** `reconfigure()` in `src/trinitywm.c`.
- **Cause:** it calls `frame_set_theme()` only for windows in
  `server->views`, which holds mapped windows, then destroys the old theme. A
  window that is still opening, or was unmapped, keeps `frame->base` and
  `frame->theme` pointing at freed memory, and uses them when it maps.
- **Reproduce:** build with `-Db_sanitize=address,undefined`. Use a client that
  unmaps its window and maps it again; reload in between.
- **Fix:** keep a list of every frame on the server and update them all before
  `theme_destroy(old)`.
- **Done when:** the steps above run clean under AddressSanitizer.

### 2. A minimised window can't be brought back
- **Where:** `xdg_toplevel_request_minimize()`, `view_iconify()`; `NextWindow`
  is still in the `planned` list in `src/action.c`.
- **Cause:** apps with their own minimise button can hide themselves, but no
  default key focuses a hidden window. Only a hand-written `ForEach` can.
- **Fix:** build simple `NextWindow` and `PreviousWindow` actions that include
  minimised windows, without the popup for now. Cycling must not reorder the
  focus list until the modifier is released, or it only swaps two windows.
- **Ask the user** which default keys to use. Nested, Cinnamon may take Alt+Tab.
- **Done when:** a window minimised from its own button comes back by keyboard.

### 3. Dragging out of a window loses the pointer
- **Where:** `process_cursor_motion()`.
- **Cause:** while a button is held in an app, motion still goes to whatever is
  under the pointer, and focus is cleared over a frame or the desktop. Text
  selection and scrollbars stop at the window's edge.
- **Fix:** while `press.active && !press.swallowed`, keep sending motion to the
  surface that got the press, in its own coordinates, until every button is
  up. Handle that surface being destroyed meanwhile. A drag and drop (B2) must
  be exempt, as it needs to enter other windows.
- **Done when:** a selection in `foot` keeps extending outside its window, and
  releasing out there ends it.

### 4. Maximised and fullscreen windows don't refit
- **Where:** `rescue_views()`, called from `layout_change()`.
- **Cause:** it skips maximised and fullscreen windows, and nothing else
  resizes them when a monitor changes size or goes away.
- **Fix:** call `apply_geometry()` for them, and bring their `restore` box back
  on screen too. Minimised windows are also skipped: fix them here or when
  they are shown again.
- **Done when:** resizing the nested window refits a maximised window.

### 5. App menus can open off the screen
- **Where:** the popup branch of `server_new_xdg_surface()`.
- **Cause:** popups are never constrained to the monitor.
- **Fix:** use `wlr_xdg_popup_unconstrain_from_box()` with the monitor's box in
  the parent window's coordinates. Do it again when the app repositions one.
- **Done when:** a menu opened near the right or bottom edge stays visible.

### 6. Smaller ones
- **Tab shown without focus:** a window that joins a `Group` with focus off
  still becomes the shown tab, as `frame_add_view()` always shows it. If that
  frame has focus, typing goes to a hidden tab.
- **Tagged frames skip the rules:** `xdg_toplevel_map()` returns before
  `update_shown_title()` and `rules_match()`, so Title, CfgDeny, Opacity and
  AllowedActions don't apply. A `Group` join also skips all but the title.

## B. Needed for real use

**Item 1 done 2026-12-25**, tested nested with a stand-in session
(`tests/wm/vt.sh`). Left for the TTY test in F:

- Ctrl+Alt+F-key really switches away, and switching back brings the picture,
  keyboard and mouse back.
- No key or modifier is stuck after coming back, in TrinityWM or in an app.
- It works during a drag, in a key chain and with a frozen app focused.

**Item 2 done 2026-12-25** (`tests/wm/drag.sh`). Mouse only: TrinityWM has no
touch input yet.

**Item 3 done 2026-12-25** (`tests/wm/primary.sh`). A press now runs its own
actions, such as Focus, before the app gets the click, so a middle click pastes
into a window that wasn't focused.

**Item 4 done 2026-12-25** (`tests/wm/keyboard.sh`). The user approved the
`Keyboard` section. Left for the TTY test, as nested the outer desktop decides
both: switching between two layouts with a `grp:` option, and Caps Lock and
Num Lock staying on over a reload that changes the layout.

Found on the way: after a click outside an open menu closed it, a second click
without moving the mouse didn't reach the window under it. **Fixed 2026-12-25**
(`tests/wm/menu-click.sh`): the pointer is brought up to date when a menu's
grab ends.

1. **Ctrl+Alt+F1 to F12, before the TTY test.** Handle
   `XKB_KEY_XF86Switch_VT_1` to `_12` with `wlr_session_change_vt()`.
   `wlr_backend_autocreate()` is passed NULL for the session now; keep it
   instead. Check these keys before grabs, chains and shortcut inhibitors, so
   nothing can block them.
2. **Drag and drop:** answer the seat's `request_start_drag` after checking its
   serial, and draw the drag icon.
3. **Middle-click paste:** the primary selection protocol.
4. **Keyboard layout:** `server_new_keyboard()` uses xkb defaults, so only the
   `XKB_DEFAULT_*` variables change it. **Ask the user** about new settings
   for layout, variant, options and repeat before adding them to the format.

## C. Tests for the window manager itself

**Done 2026-12-25.** `tests/wm/test_wm.py`, run by `meson test`. Each bug it
covers was checked to fail on the code from before its fix. Headless wlroots
has no pointer, no keyboard and a monitor that can't change, so these still
need the nested scripts in `tests/wm/`, read by eye: A3 (dragging out of a
window), A4 (monitor changes), holding Alt while cycling windows, focus after
Detach, and all of section B. One bug was found and fixed on the way: a reload
on a real terminal changed Mod from Super to Ctrl+Alt.

No test covered `src/trinitywm.c`. Add one that starts TrinityWM with
`WLR_BACKENDS=headless WLR_RENDERER=pixman`, opens test clients, drives it
with `trinitywm-ctl` and checks `trinitywm-ctl windows`.

- Start from `tests/wm/`: a scripted Wayland client and the scripts used to
  reproduce section A. They print results but don't pass or fail yet.
- Start with: open and close, minimise and restore, maximise, tabs and detach,
  reload with windows open, reload with a broken file, a clean exit.
- Add a regression test for each bug in A that can be reached this way.
- Run it with AddressSanitizer as well.

## D. Split `src/trinitywm.c` (4,286 lines)

Do it after C, so the tests catch mistakes. Move code only, with no behaviour
changes in the same commit. Suggested files: input, windows and focus,
outputs, xdg-shell with decorations, and startup. `frame_set_dialog()`,
`view_parent()` and a few others reach past `struct view` into
`struct xdg_view`; put those behind `view_impl`, as XWayland will need it.

## E. Docs

- `HANDOFF.md`: done 2026-12-25.
- `docs/feature-plan.md`: the header says it is waiting for approval; it was
  approved in `feature-plan-decisions.md`.
- The comment in `xdg_toplevel_request_maximize()` says maximising isn't
  supported.

## F. Then

1. The TTY smoke test. Agree the quit and recovery steps with the user first,
   and have SSH from another machine ready.
2. Milestone 6. Suggested, for the user to decide: move the Alt-Tab popup up
   from milestone 7.

The message to start the next chat with is at the end of `HANDOFF.md`.
