# Feature plan decisions

From Nebulung, 2026-12-25, answering docs/feature-plan.md §18
(relayed via Megan).

1. **Whole plan approved.** Build in milestone order; each stage is a
   usable stopping point.
2. **Format 1 block syntax everywhere** (`Section { Key = "value" }`),
   one parser for settings, keys, mouse, menus, rules and theme.
3. **Key syntax: Openbox `W-S-a`**, with PekWM `"Mod4 Shift a"` parsed so
   PekWM key files can be imported.
4. **Per-app rules merge in order** (later rules override only what they
   set), not first-match-wins.
5. **Workspaces shared across all monitors** (PekWM/Openbox way), not one
   set per monitor.
6. **Everything has to be skinnable** (Nebulung, 2026-12-25). Menus and
   dialogs drawn by TrinityWM and themeable, like every other surface:
   frames, menus, dialogs, popups, Alt-Tab, search, command dialog,
   workspace popup, status popup. No unskinnable surfaces. This is a
   governing principle, not just a menu choice.
7. **XWayland after milestone 5**, as recommended.
8. **Yes:** texture part type and all three theme loaders (PekWM, then
   Openbox, then Emerald) added to the theme build order as in §15.

Licence note from the plan stands: Openbox core GPL-2.0-or-later (adapt
with notices), Openbox actions reimplemented (no headers), PekWM
GPL-2.0-only (ideas, never code), Emerald engine or-later, themer/headers
study only.
