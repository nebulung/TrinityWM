# TrinityWM feature plan

Status: **approved 2026-12-25**, with the choices in
[feature-plan-decisions.md](feature-plan-decisions.md); where the two differ,
the decisions win. This is the plan as it was approved, so it doesn't track
what is built: see [README.md](../README.md) and [HANDOFF.md](../HANDOFF.md).

TrinityWM takes the best idea from PekWM, Openbox and Emerald in every
area, and puts them in one skinnable Wayland window manager. It should also
load all three WMs' themes.

Sources: [openbox-behaviour.md](research/openbox-behaviour.md),
[pekwm-behaviour.md](research/pekwm-behaviour.md),
[emerald-themes.md](research/emerald-themes.md),
[pekwm-openbox-themes.md](research/pekwm-openbox-themes.md),
[theme-format-2-proposal.md](theme-format-2-proposal.md).

Licence rule:
- Openbox's core `openbox/*.c` files are GPL-2.0-or-later, so their code may
  be adapted, keeping notices and marking changes. Its `actions/*.c` files
  have no header, so we reimplement them from their behaviour.
- PekWM is GPL-2 only, so we take its ideas, never its code.
- Emerald's engine code is "or later". Its themer and headers are study only.

Each line below gives the pick, then where it comes from: **OB** for
Openbox, **PK** for PekWM, **EM** for Emerald, **new** for our own idea.

## 1. Config files

- Keep the format 1 block syntax, `Section { Key = "value" }`. It is
  already close to PekWM's. (PK)
- Use one parser for every file: settings, keys, mouse, menus, rules and
  theme. (PK)
- Add comments (`#`, `//`, `/* */`), `INCLUDE = "file"`, variables
  `$name` with `$_ENV` for the environment, and templates
  (`Define` / `@name`). Variables get a loop guard, which PekWM lacks. (PK)
- Layering: a system file holds the defaults, and the user file holds only
  their changes. Upgrades then never mean editing user files. (PK)
- Built-in fallback bindings, so a missing or broken config still lets you
  open a terminal and quit. (OB)
- A bad entry logs a warning, is skipped and never stops startup. The
  error is also shown on screen. (OB)
- Reload by action, by SIGHUP or by the CLI. Only changed files are
  re-read. If the new config is broken, the old one stays. (PK + OB)
- `COMMAND = "cmd"`, where a command's output becomes config, is allowed
  for menus only. It runs async, with a timeout. (PK, made safe)

## 2. Actions: one language for everything

- A binding, menu item, rule or CLI call holds a list of actions, run in
  order. (OB + PK)
- One action parser is shared by keys, mouse, menus, the command dialog
  and the CLI. (PK)
- Each action declares where it is legal (window, root, menu…), and the
  parser rejects misuse with a clear message. (PK)
- `If` / `ForEach` / `Stop`, with queries on state, app_id, title, desktop
  and monitor. This allows run-or-raise or "minimise all others" without a
  scripting language. (OB)
- Action set: Openbox's full list (survey §Actions) plus PekWM's extras:
  - FillEdge, MaxFill, GrowDirection
  - SetGeometry with %
  - tab actions
  - FindClient, ShowSearchDialog, ShowCmdDialog
  - SetOpacity
  - WmSet, for runtime overrides
  - Setenv
  - SendKey, through virtual keyboard

  Names use Openbox's spelling where both WMs have the action. (OB + PK)
- Execute passes the window's pid and id, plus an xdg-activation token so
  launched apps get focus correctly. (OB + PK, adapted)

## 3. Keyboard

- Syntax: Openbox's `W-S-a`. It is shorter than PekWM's
  `"Mod4 Shift a"`. Both are parsed, so PekWM key files can be imported.
  Keys are matched by keysym through xkbcommon, so layout changes just
  work. (OB, adapted)
- Key chains, nested without limit. (OB + PK)
- Additions:
  - a 3 s timeout and an abort key (OB)
  - a popup listing the keys typed so far, after 1 s (OB)
  - `chroot`, which stays inside a chain to give modal keymaps such as a
    resize mode (OB)
- Context keymaps (MoveResize, Menu, Dialog) fall back to Global. PekWM's
  bug that stops chains in those contexts is not copied. (PK)
- Per-binding `repeat`. `grab=no` passes the key through to the app. (OB)
- A key that is both a binding and a chain prefix is rejected at load
  time. (OB)
- Honour keyboard-shortcuts-inhibit, so VMs and remote desktops can take
  all keys. (new)

## 4. Mouse

- Bindings are context × button × event → action list. (OB + PK)
- Contexts are Openbox's set (Titlebar, each edge and corner, each button,
  Client, Frame, Root…) plus PekWM's screen-edge zones (EdgeSize).
  (OB + PK)
- Events:
  - Press, Release, Click, DoubleClick and Drag (with a threshold) (OB)
  - Enter, Leave and EnterMoving, where a dragged window hits a screen
    edge (PK)
- Context fallback: an unbound corner falls back to its edge, and an
  unbound button falls back to the Titlebar. Fewer lines to write. (OB)
- Maximised windows: titlebar corners act as the nearby buttons (Fitts's
  law), and there are no resize zones. (OB)
- Focus model is plain mouse config. Sloppy focus = `Enter = Focus`.
  Shipped as two example files. (PK)
- Scroll arrives as axis events, mapped to Up/Down buttons. (adapted)

## 5. Per-app rules (autoproperties)

- Match on app_id and title. Role, instance and type are used only for
  XWayland. (adapted)
- Regexes, with `/re/i` and `/re/!` for case-insensitive and inverted
  matches. (PK)
- Every matching rule applies in file order. A later rule overrides only
  the values it sets, and `default` means leave alone. This lets you layer
  general rules, then specific ones. Openbox's bug where a later rule wipes
  an earlier size is not copied. (OB, with PekWM's survey agreeing merge
  is friendlier)
- When rules apply: New, Transient, Workspace and Reload. (PK)
- A rule can be limited to some workspaces. (PK)
- Properties: Openbox's set plus PekWM's: (OB + PK)
  - geometry in % (frame or client size)
  - per-app placement list
  - opacity
  - Skip (snap, menus, focus cycling, taskbar)
  - Allowed/DisallowedActions
  - CfgDeny, to ignore an app's maximize, fullscreen or activation
    requests
  - Group
- TitleRules: a regex rewrites the shown title. (PK)
- DecorRules: pick a theme variant per app. (PK) This ties into theme
  step 4.
- A system quirks file loads after the user's file. (PK)
- A CLI command lists open windows with their app_id and title, so writing
  rules is easy. (OB obxprop idea)

## 6. Frames and tabs

- Build the frame/client split now: every window sits in a frame that can
  hold several clients as tabs. PekWM warns that adding it later is
  expensive. (PK)
- A new window joins: a tagged frame → a rule's group → a new frame. (PK)
- Tagging (one frame swallows new windows), marking + AttachMarked,
  dragging a tab onto another frame, and detach or detach-and-split. (PK)
- The frame owns geometry and state. Inactive tabs resize lazily. (PK)
- Default: autogrouping off. One window, one frame, as now.

## 7. Focus

- MRU focus list. A new window goes second when it doesn't take focus.
  (OB)
- Options:
  - FocusNew, FocusNewChild (OB + PK)
  - follow-mouse with a delay and raise-on-focus (OB)
  - focus is never moved by the scene changing under the pointer, only by
    real motion (OB)
- Focus-stealing prevention: Openbox's policy (relatives, other desktop,
  user active within 1 s) and PekWM's ms setting. On Wayland the input is
  xdg-activation tokens. A refused activation turns into urgency.
  (OB + PK, adapted)
- Fallback after close: window under the pointer (sloppy) → MRU on this
  desktop. Raise after close: Always/Never/IfCovered. (OB + PK)
- Each workspace remembers its last focused window. (PK)
- Modal dialogs take focus from their parent. (OB)
- Directional focus uses Openbox's scoring. (OB, GPL2+ code)

## 8. Stacking and layers

- Layers: desktop < below < normal < above < fullscreen. Each is a
  wlr_scene tree, interleaved with layer-shell. (OB + PK)
- Fullscreen stays on top only while it or its dialog is focused, so
  Alt-Tab over a game works. (OB)
- Raise keeps modals and transients above their parent. Lower pushes the
  family down together. (OB)
- A new unfocused window goes just under the focused one. (OB)
- The RaiseLower action. (OB)

## 9. Placement

- An ordered fallback list of methods, with a per-app override, e.g.
  `"CenteredOnParent Smart UnderMouse"`. (PK)
- "Smart" = Openbox's least-overlap search, adapted from its code. It
  beats PekWM's first empty spot. (OB, GPL2+ code)
- Other methods: Centered, CenteredOnParent, UnderMouse, MouseNotUnder.
  (PK + OB)
- Monitor choice: rule > parent > configured (mouse/active/primary). (OB)
- Keep at least 10% on screen, never push a titlebar above the top edge,
  shrink oversized windows to fit. (OB)

## 10. Move, resize, snap

- Snapping has separate Attract and Resist distances for windows and for
  edges, with two-tier edges (usable area, then the physical edge).
  (PK + OB)
- Dragging a maximised edge away unmaximises that axis, and dragging back
  remaximises it. (OB)
- Esc cancels a move or resize to the original geometry, and Enter
  commits. (OB)
- Keyboard move/resize mode: arrows, Ctrl for 1 px, Shift to jump to the
  next edge. (OB)
- Mod+drag resize picks the corner from the pointer's quadrant. (Already
  done.)
- Status popup with the size or position, in cells for terminals. (OB + PK)
- Edge warp: hold a dragged window at the screen edge to switch desktop.
  (OB + PK)
- Maximise horizontally or vertically. Also:
  - MaxFill (grow to the neighbouring windows) (PK)
  - FillEdge (N% of an edge, a light form of tiling) (PK)
  - MoveToEdge, GrowToEdge, MoveResizeTo with % (OB)
- Shade (roll up to the titlebar). (OB + PK)

## 11. Workspaces and monitors

- A workspace grid (rows × cols), names, wrap rules,
  back-and-forth. (PK + OB)
- "Last workspace" is recorded only after 750 ms there. (OB)
- A popup with the name and a mini grid on each switch. (OB + PK)
- Sticky (omnipresent) windows. Show-desktop with two modes. (OB)
- Add or remove workspaces at runtime. (OB)
- Usable area = output − layer-shell exclusive zones − per-output margins.
  Zones are capped at half the screen. (OB, adapted)
- The active monitor is the one with the moving window, else the focused
  window, else the pointer. (OB)
- Hooks run a script on monitor changes, async. (PK)
- Taskbars and pagers via wlr-foreign-toplevel. Workspaces are exported
  once wlroots has ext-workspace. (adapted)

## 12. Menus

- One menu file model: root menu, window menu, named menus, separators
  with labels, icons. (OB + PK)
- Dynamic menus: a command's output is a menu, rebuilt each time it opens.
  It runs **async** with a timeout. Both originals freeze the WM.
  (OB + PK, fixed)
- Built-in menus:
  - window menu (OB)
  - window list: per desktop or combined (OB)
  - iconified list (PK)
  - attach-to-frame lists (PK)
  - theme picker (PK)
- Keyboard: `_X` mnemonics, arrows, number keys. Ctrl+select keeps the menu
  open. Press-drag-release. Submenus flip at the screen edge. (OB + PK)
- Menus are drawn by the compositor and skinned by the theme. (new)
- Optional: import an Openbox `menu.xml` or a PekWM `menu`. (new)

## 13. Window cycling and dialogs

- Alt-Tab with:
  - a list or icon popup and a temporary raise (OB)
  - release to commit, Esc to cancel (OB)
  - live updates (OB)
  - optional all desktops (OB)
  - a target outline (OB)
- Search dialog: type to filter window titles, Enter jumps to the window.
  Cheap and very useful. (PK)
- Command dialog: input runs as an action, or else as a command. It has
  history and Tab completion. (PK)
- Not responding: ping after a close request, show "[Not Responding]",
  offer End Process. (OB, adapted)
- Urgency: the frame switches to the theme's Attention look until it is
  focused. (PK + OB)

## 14. Control, session, startup

- `trinitywm-ctl` over a Unix socket, using the same action parser. It can
  run actions, list windows and reload. Build it early, since it helps
  testing. (PK + OB)
- Autostart: a `start` script, then XDG autostart. (PK + OB)
- Flags: `-c`, `-s` (done), plus `--debug`. (OB)
- Remember window geometry per app_id, optional. (OB idea, portable part)
- A UI scale factor for the WM's own UI, on top of per-output scale. (PK)
- Running as a login session (milestone S):
  - `trinitywm.desktop` in `wayland-sessions` and a `start-trinitywm`
    script that sets the environment and imports it into systemd/dbus.
  - XWayland, with the X11 window types and size hints mapped to rules.
  - ext-session-lock (swaylock), idle-notify and idle-inhibit.
  - screencopy and export-dmabuf, so xdg-desktop-portal-wlr can do
    screenshots and screen sharing; data-control for clipboard managers.
  - output-management (wlr-randr, kanshi) and gamma control.
  - pointer-constraints and relative-pointer for games.
  - Tested on a TTY on real hardware, not only nested.

## 15. Themes

- Format 2 build order stays as approved, steps 1–5 (step 1 done).
- **Proposed addition:** a "texture" part type: solid colour, gradient
  (horizontal, vertical, diagonal, pipe…), bevel and border. Openbox and
  PekWM themes need it, and it lets our own themes avoid PNGs.
- **Proposed new steps after step 5:**
  1. PekWM theme loader: pixmaps + textures. Closest to our model.
  2. Openbox theme loader: `themerc` textures + XBM button masks.
  3. Emerald: pixmap engine first, then the code-drawn engines one by one,
     each checked against Compiz in a VM.
- Day/night theme variants. (PK `pekwm_sys` idea)
- Theme-set wallpaper, optional. (PK)
- Loaders read the user's own theme files. We never bundle third-party
  themes.

## 16. Not carried over

These don't fit Wayland, or have a better Wayland replacement:
- Openbox's dock and PekWM's harbour (dockapps). Layer-shell panels
  replace them.
- In-place restart that keeps windows. A Wayland compositor can't restart
  without closing every app, so reload must cover everything.
- XSMP sessions.
- X property tricks (`$@ATOM`, Xresources).
- Passive grabs and client restack requests.
- Size increments and aspect ratios. These are XWayland only.

## 17. Proposed milestones

Each milestone is a set of small commits that build and run nested.

| # | Milestone | Theme steps alongside |
|---|---|---|
| 2 | Config parser upgrade (comments, INCLUDE, variables, templates, layering); action lists + one parser; reload; `trinitywm-ctl` | Step 2: Fill, Attention key |
| 3 | Keys (chains, chroot, popup); mouse contexts × events; context fallback; If/ForEach | — |
| 4 | Frame/client split, tabs, grouping; shade, maximise, iconify, sticky, above | Step 3: buttons and states |
| 5 | Per-app rules; placement list + Smart; snapping; keyboard move/resize; layers; focus policy; urgency | Step 4: variants |
| 6 | Workspaces, multi-monitor, layer-shell, foreign-toplevel | Step 5: shadows |
| S | Session: login entry, XWayland, lock, idle, screencopy and portals, clipboard, output management (§14). After this it can replace the desktop. | — |
| 7 | Menus (incl. dynamic), Alt-Tab popup, search and command dialogs | Texture parts |
| 8 | Theme loaders: PekWM, then Openbox, then Emerald | — |

## 18. Decisions needed from you

1. Is the whole plan approved, or do you want changes per area?
2. Keep the format 1 block syntax for every config file (recommended), or
   use something else?
3. Key syntax: Openbox `W-S-a` (recommended, with PekWM files importable)
   or PekWM's `"Mod4 Shift a"`?
4. Per-app rules: merge in order (recommended) or first match wins
   (PekWM)?
5. Workspaces: one set shared by all monitors (both WMs) or one set per
   monitor (the usual Wayland way)?
6. Dialogs and menus drawn by TrinityWM (themeable, recommended), or as
   separate layer-shell apps?
7. XWayland: which milestone? It makes X11 apps, window types and size
   hints work. Recommended: after milestone 5.
8. Add the texture part type and the three theme loaders to the theme
   build order as listed in §15?
