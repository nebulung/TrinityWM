# PekWM non-theme survey (behaviour)

Source: HEAD 2026-01-03. Read only, nothing built or run. Paths: `src/` unless they start `data/`, `doc/`, `test/`. Licence: headers say "GNU GPL", see LICENSE (v2); none say "or later", so study only, do not copy.
Marks: **[T]** take into TrinityWM · **[A]** adapt (idea ports, mechanism changes) · **[X]** X11-only, skip.
"Not verified" = bugs below come from reading code, not from running it.

## 0. Licences
- `LICENSE` = GPL v2 text.
- Source headers: "This program is licensed under the GNU GPL. See the LICENSE file" (e.g. `wm/Client.cc:1-10`, `lib/CfgParser.cc:1-6`). No version number, **no "or later" in any header** (grep of src, test, data, doc: zero hits). Same wording in all `wm/`, `tk/`, `cfg/`, `ctrl/`, `dialog/`, `bg/`, `panel/`, `sys/`, `screenshot/` files and nearly all of `lib/`.
- No licence header: `lib/Md5.cc`, `lib/Timeouts.hh`, `panel/PanelAction.hh`, `test/test.hh`, `test/system/*.cc`, `test/system/test_util.hh`.
- `wm/Client.cc` also credits aewm++ (Frank Hale).
- `data/` config files checked (config, keys, mouse, autoproperties…) say public domain: safe to copy defaults.
- For the lead: GPL v2 s.9 allows any version when a program names none, but the headers point to a v2 LICENSE file. Treat "or later" as **unconfirmed**; get a decision before copying code. Reimplementing ideas is unaffected.

## 1. Config format
- [T] One block syntax for every file: `Section = "name" { Key = "value" }`; `;` or newline ends an entry; `{` may be on next line. `lib/CfgParser.cc:532-593`. One parser for config, keys, mouse, menu, autoprops, theme.
- [T] Comments `#`, `//`, `/* */`. `:570-586, 798-828`.
- Values must be quoted; `\` escapes, `\`+newline continues. `:637-669`. Names case-insensitive.
- [T] `INCLUDE = "file"`, anywhere, inside sections too; retried relative to including file. `:695-699, 478-530`. Lets user files layer over system files.
- [A] `COMMAND = "cmd"`: stdout parsed as config, run via `sh -c` with script dir prepended to PATH. `:699-702`, `lib/CfgParserSource.cc:112-146`. Powerful, but runs code at load and blocks; keep for menus, never for themes.
- [T] Variables `$x`, `${x}`; `$_X` = environment (read and set); recursive expansion. `lib/CfgParser.cc:877-1000`, `lib/CfgParserVarExpander.cc`. Built-ins `$_PEKWM_{ETC,SCRIPT,THEME,CONFIG}_PATH`, `$_PEKWM_CONFIG_FILE` (`wm/pekwm.cc`, doc/configuration.md). Recursive loop has no cycle guard (`CfgParser.cc:887-902`): add one.
- [X] `$@ATOM` (root window property) and `$&Resource` (Xresources). `lib/CfgParserVarExpanderX11.cc:16-62`.
- [T] Templates: `Require { Templates = "True" }`, `Define = "n" {…}`, `@n` to expand, later keys override. `lib/CfgParser.cc:720-730, 757-796`; autoprops only + themes (`wm/AutoProperties.cc:231-252`).
- [T] Layered override: `data/config` = `INCLUDE` system `config_system` + user deltas (parse with overwrite). Upgrades don't require editing user files.
- [T] First run copies autoproperties, config, keys, menu, mouse, start, vars into user dir; falls back to system file. `wm/Config.cc:1016-1060`.
- [T] Reload only reparses changed files (mtime list); files with COMMAND always reparse. `lib/CfgParser.cc:25-48`, `wm/AutoProperties.cc:193-204`.
- Main sections (`wm/Config.cc:239-700`): `Files` (:331), `MoveResize` (:361), `Screen` (:382, `Placement` :512, `UniqueNames`), `Menu` (:543, icons :585), `CmdDialog` (:610), `Harbour` (:631), `Sys` (:677), `Hooks` (`tk/Hooks.cc:36-67`), `Debug`, `Theme` override. Defaults: `data/config_system`.
- Screen keys worth copying (`wm/Config.cc:385-440`): Workspaces, WorkspacesPerRow, WorkspacesBackAndForth, WorkspaceNames, EdgeSize, EdgeIndent, DoubleClickTime, TrimTitle, FullscreenAbove, FullscreenDetect, ShowFrameList, ShowStatusWindow(+CenteredOnRoot), ShowClientID, ShowWorkspaceIndicator(+Scale, Opacity), PlaceNew, FocusNew, FocusNewChild, OnCloseFocusStacking, OnCloseFocusRaise, FocusStealProtect, CurrHeadSelector, ReportAllClients, WarpPointerOn, Scale.
- [T] `Hooks { OnMonitorChange, OnMonitorConfigurationChange }` run a script with env vars; `tk/Hooks.cc:69-95`. Waits for the script (blocking): make async.
- `start` script: run once at startup, not on restart, `--skip-start`. `wm/WindowManager.cc:217-235`. [T].

## 2. Keybindings
- File sections: `Global`, `MoveResize`, `InputDialog` (old name `CmdDialog`), `Menu`. `wm/KeyGrabber.cc:92-160`.
- [T] `KeyPress = "Mod Mod Key" { Actions = "A x; B y" }` — several actions per binding. Parse: `tk/Action.cc` `parseKey` (~:640-690).
- Modifiers: Shift, Ctrl, Mod1-5, None, Any (`tk/Action.cc:214-225`). Key: keysym name, `#<keycode>`, or `Any` (catch-all). [A] use xkbcommon; `#code` form useful for layout independence.
- [T] Chains: `Chain = "Ctrl Mod4 C" { KeyPress… ; Chain = "G" {…} }`, unlimited nesting. `wm/KeyGrabber.cc:165-184, 330-389`. Modifier keys alone don't break a chain (:345); any unmatched key ends it. No timeout, no on-screen hint: add both.
- Bug (not verified): sub-chain lookup always searches `_global_chain` (:330), so chains declared in Menu/MoveResize/InputDialog never match; `parseMenuChain` also recurses via `parseGlobalChain` (:283).
- [T] Context fallback: menu/dialog bindings tried first, then Global. `:366-388`.
- [X] XGrabKey × NumLock/ScrollLock/CapsLock permutations. `:279-310`. Compositor filters in seat key handler.
- Bug: `data/keys:154` binds `AttachFrameInNextFrame`/`PrevFrame`; handler exists (`wm/ActionHandler.cc:266-270`) but the name is missing from the action map (`tk/Action.cc:84-91`), so it can't be configured.
- [T] Default layout worth mining: `data/keys` — direct binds for common ops, `Ctrl Mod4 <letter>` chains grouped by topic (move-to-edge, menus, grouping, decor, window, frames, workspaces, exec, wm, skip).
- MoveResize mode defaults `data/keys_moveresize` (arrows move, Mod+arrows resize, Shift = 1px, `s` snap, Esc/q cancel, Return end). Menu: `data/keys_menu`. Dialog: `data/keys_inputdialog` (emacs-like, Tab complete, `Any Any`=Insert).

## 3. Mouse bindings
- Contexts (`wm/Config.cc:1131-1260`): `FrameTitle`, `OtherTitle` (WM's own windows), `Client`, `Root`, `Menu`, `Other`, `ScreenEdge{Up,Down,Left,Right}`, `Border{Top,Bottom,Left,Right,TopLeft,…}`. [T]
- Events (`wm/Config.cc:74-83`): ButtonPress, ButtonRelease, DoubleClick, Motion (with `Threshold` px), MotionPressed, Enter, Leave, EnterMoving (dragged window hits a screen edge). [T] whole set.
- Button = 1..n or Any, plus modifiers; first match wins. `wm/ActionHandler.cc:596-630`.
- [T] Each action is only legal in some contexts: per-action bitmask, checked at parse time. `tk/Action.cc:32-132`. Good error reporting; also marks what the CmdDialog may run (CMD_OK).
- [A] Click on a tab acts on that tab's client, else active client. `wm/WindowManager.cc:1212-1235`.
- [X] Client-area clicks: passive grabs + ReplayPointer. `wm/Client.cc:842-870`, `wm/PDecor.cc:647`. In wlroots: inspect button event, then forward or swallow.
- [T] Focus policy is just mouse config: `mouse_click` vs `mouse_sloppy` files add `Enter = Focus` lines; `$CLIENT_CLICK="Focus"` or `"Focus; Raise"` toggles click-to-raise. `data/mouse`.
- [T] Defaults (`data/mouse_system`): title 1 raise/focus/activate tab, 2 activate tab, 3 window menu, wheel cycles tabs, Ctrl+wheel reorders, Mod1+wheel sends to workspace, double-1 maxfill, double-2 shade, drag-1 move, drag-2 grouping; Mod+drag anywhere on client moves/resizes; root wheel switches workspace; edges click/wheel/drag-warp.

## 4. Actions (full list)
Map `tk/Action.cc:32-132`, arg parsing `:265-600`, dispatch `wm/ActionHandler.cc:122-460`. Docs `doc/actions.md`. All [T] unless marked.
- Focus: Focus, UnFocus, ActivateOrRaise, FocusWithSelector `pointer|workspacelastfocused|top|root …` (fallback list, `ActionHandler.cc:1147`), FocusDirectional `up|down|left|right [raise]`, NextFrame/PrevFrame/NextFrameMRU/PrevFrameMRU `alwaysraise|endraise|neverraise|tempraise [includeIconified]`.
  - Bug: map spells neverraise `NEVP_ERRAISE` (`tk/Action.cc:230`).
- State: Set/Unset/Toggle `Maximized h v | Fullscreen | Shaded | Sticky | AlwaysOnTop | AlwaysBelow | Decor name | DecorBorder | DecorTitlebar | Iconified | Tagged behind | Marked | Skip x | CfgDeny x | Opaque | Title text | HarbourHidden | GlobalGrouping` (`tk/Action.cc:134-154`). Menu windows accept Sticky.
- Geometry: MaxFill h v; GrowDirection dir; SetGeometry `WxH+X+Y(%) [head|screen|current] [HonourStrut]`; MoveToEdge (13 positions); FillEdge edge pct(default 33); MoveToHead n|left|right|up|down|name; Move; Resize [edge]; MoveResize (keyboard mode).
- Stacking: Raise [family], Lower [family] (family = transients together, `ClientMgr::familyRaiseLower`).
- Close: Close, CloseFrame (all tabs), Kill.
- Tabs: ActivateClient, ActivateClientRel ±n, ActivateClientNum n, MoveClientRel ±n, GroupingDrag behind, AttachMarked, AttachClientInNextFrame/PrevFrame, Detach, DetachSplitHorz pct, DetachSplitVert pct.
- Workspaces: GotoWorkspace / SendToWorkspace [keepfocus] / WarpToWorkspace (edge drag only).
- Find: FindClient regex, GotoClientID n.
- Run: Exec (no shell, argv split), ShellExec, Setenv name [value] (affects later launches). `ActionHandler.cc:633-655`. Exec exports `CLIENT_PID`, `CLIENT_WINDOW` (`wm/Client.cc:1996`) [A: pass pid + an id].
- WM: Reload, Restart, RestartOther cmd [A/X], Exit.
- UI: ShowMenu name [sticky], HideAllMenus, ShowCmdDialog [prefill], ShowSearchDialog [prefill].
- Misc: SetOpacity focused unfocused; WarpPointer x y [A]; SendKey "mods key" (`:1209`, synthetic XSendEvent) [A: virtual-keyboard via seat, to focused surface]; Sys … ; WmSet `Scale f | WorkspaceName s` (runtime overrides, `:1087-1140`) [T]; Debug.
- Move/resize mode: MoveHorizontal/Vertical, ResizeHorizontal/Vertical (px or %), MoveSnap, Cancel, End.
- Menu: NextItem, PrevItem, GotoItem n, Select, EnterSubmenu, LeaveSubmenu, Close.
- Dialog: Insert, Erase, Clear, ClearFromCursor, ClearToCursor, Exec, Close, Complete, CompleteAbort, CursNext/Prev/Begin/End, HistNext/Prev.

## 5. Autoproperties
File `data/autoproperties`; code `wm/AutoProperties.cc`.

### Matching
- [A] `Property = "name,class[,role[,title[,applyon]]]"` regexps (extended form needs templates). `:346-381`. Or `Title=`, `Role=`, `ApplyOn=` inside. `:383-408`. Wayland: `app_id` + title; XWayland: instance/class/role. No role or instance for native xdg-shell.
- [T] Regex flags `/re/i`, `/re/!` (invert). `lib/RegexString.cc:99-150`.
- [T] **First match wins**; no merging. `:300-326`. (Merging in order would be friendlier.)
- [T] `Workspace = "0 1" { Property… }` restricts rules to workspaces. `:607-627`.
- [T] ApplyOn: Start (pre-existing windows), New, Reload, Workspace (sent to another ws), Transient, TransientOnly. `:22-28`, `wm/Client.cc:1080-1104`. Start/Reload [A]: compositor has no "adopt existing windows".
- [T] Title is matched at map time; title changes re-evaluate only TitleRules/decor. `wm/Client.cc:1260-1302`.
- System quirk file `autoproperties_clientrules` loaded after user file, user wins by order. `:156-191`, `data/autoproperties_clientrules`. [T]

### Properties (`:31-56, 867-1009`; applied `wm/Client.cc:1106-1166`, `wm/Frame.cc:55-177`)
- [T] Sticky, Shaded, MaximizedVertical, MaximizedHorizontal, Iconified, Fullscreen, Border, Titlebar, Workspace (1-based), Layer, Decor, Opacity "focused unfocused", Icon (override).
- [T] FrameGeometry / ClientGeometry (`WxH+X+Y`, %; frame wins); position given ⇒ skip placement.
- [T] PlaceNew bool; Placement "models…" (per-app override); FocusNew; Focusable.
- [T] Skip: Snap, Menus, FocusToggle, Pager, Taskbar (`tk/Action.cc:234-240`). Pager/Taskbar [A] → foreign-toplevel export.
- [A] CfgDeny: Position, Size, Stacking, ActiveWindow, MaximizedVert/Horz, Hidden, Fullscreen, Above, Below, Strut, ResizeInc (`tk/Action.cc:168-179`). Wayland equivalents: ignore xdg-activation, maximize/fullscreen/minimize requests; XWayland gets the rest. Strut → layer-shell exclusive zone.
- [T] AllowedActions/DisallowedActions: Move, Resize, Iconify, Shade, Stick, MaximizeHorizontal, MaximizeVertical, Fullscreen, SetWorkspace, Close. `wm/Config.cc:33-44`, `wm/Client.cc:1168-1204`.
- [T] Group = "name" { Size (0 = unlimited), Behind, FocusedFirst, Global, Raise } `:448-493`.

### Type rules
- [A] `TypeRules { Property = "DIALOG" {…} }`: Desktop, Dock, Toolbar, Menu, Utility, Splash, Dialog, DropdownMenu, PopupMenu, Tooltip, Notification, Combo, DnD, Normal. `:65-81, 629-674`; built-in defaults `:676-842`; `data/autoproperties_typerules`. Order: name rule → type rule → `_NET_WM_STATE` (`wm/Client.cc:925-985`) → name rule again, so name rules win (`:300-331`). Wayland has no window type except parent/dialog; types exist only for XWayland; layer-shell replaces Dock/Desktop/Notification.

### Title / decor / harbour rules
- [T] `TitleRules { Property { Rule = "/regex/replacement \1/" } }` display-only rename. `:495-529`, `wm/Client.cc:1288-1302`. Cheap, popular.
- [T] `DecorRules { Property { Decor = "TERM" } }` picks a theme decor per app. `:531-566`. Priority autoprop → typerule → decorrule (`wm/Client.cc:1464-1484`). Relevant to theme format.
- [A] `Harbour { Property { Position = "n" } }` dock order (1 2 3 0 0 -3 -2 -1). `:568-605`. Bug: pushes to `_decor_prop_list` not `_dock_app_prop_list`, so ordering likely never applies.

## 6. Grouping / tabbing
- Model: every window lives in a Frame (decor + N clients, one active); tabs are the titlebar segments. `wm/Frame.cc:55-177`, `wm/PDecor.cc`. [T] Build frame/client split from the start: retrofitting is expensive.
- [T] Join order for a new window (`wm/Client.cc:300-379`): tagged frame → saved frame id (restart) → autoprop group → new frame.
- [T] Group match (`wm/ClientMgr.cc:22-105`): same group name or matching rule; size limit; same workspace and not iconified unless `Global`; `FocusedFirst` tries focused frame.
- [T] `Behind` = don't activate; `Raise`. `wm/Client.cc:381-404`.
- [T] **Tagging**: one frame swallows all new windows until unset (optionally in background). `wm/Client.cc:333-354`, `wm/Frame.cc:1361-1368`.
- [T] **Marking** windows then AttachMarked. `wm/ActionHandler.cc:1469-1488`; marker shown in title (`wm/PDecor.cc:157`).
- [T] Drag tab/window onto another to group, drop elsewhere to detach; status label follows pointer; only onto Normal-ish layer. `wm/GroupingDragEventHandler.cc:52-195`.
- [T] Menus AttachClient / AttachFrame / AttachClientInFrame / AttachFrameInFrame. `wm/FrameListMenu.cc:113-304`.
- [T] Attach next/prev frame, detach, detach-with-split. `wm/ActionHandler.cc:1421-1543`, `wm/Frame.cc:914-937`.
- [T] Frame owns state (geometry, ws, layer, sticky, shade, max, decor) and copies it onto the client being activated. `wm/Frame.cc:501-540, 710-737`. Inactive tabs are resized lazily (`:1070-1081`).
- [T] Global switch for autogrouping (`GlobalGrouping`). `wm/ClientMgr.cc:14-30`.
- [T] ReportAllClients: whether pagers see every tab or only the active. `wm/Workspaces.cc:1116-1175`.
- Window ids stay stable per client; frame ids persisted on window properties. `wm/Frame.cc:456-486, 868-912`.

## 7. Focus
- [T] No "focus model" setting: sloppy vs click = Enter bindings (§3).
- [T] `Focus` action deliberately doesn't warp pointer. `wm/ActionHandler.cc:122-130`.
- [T] MRU list kept separately from creation order; Skip-FocusToggle windows not added. `wm/WindowManager.cc:1462-1538`.
- [T] Alt-tab: optional centred list, cycles while modifier held, release commits; tempraise restores order; iconified restored on commit. `wm/FocusToggleEventHandler.cc:52-262`. Current workspace + sticky only.
- [T] New window focus: FocusNew, FocusNewChild (transient of focused), autoprop override. `wm/Client.cc:427-448`.
- [T] FocusStealProtect ms: don't steal if focused window had activity within N ms. `wm/WindowManager.cc:1771-1787`. Feed from last key/button time. `_NET_WM_USER_TIME` not used.
- [T] On close: MRU (default) or stacking order; raise Always/Never/IfCovered (>50% overlap). `wm/Workspaces.cc:1236-1350`.
- [T] Per-workspace last focused, restored on switch. `wm/Workspaces.cc:72-95, 685-745`.
- [T] Directional focus scoring: centre-to-centre distance + half-screen penalty when not overlapping on the cross axis. `wm/Workspaces.cc:1373-1470`. Small, self-contained.
- [A] Enter-event suppression after WM-caused mapping (menus, indicator) so sloppy focus doesn't jump. `wm/WindowManager.cc:1385-1420`. Wayland: only focus on real pointer motion.
- [T] WarpPointerOn New/FocusChange (optional).

## 8. Stacking / layers
- [T] Layers: Desktop < Below < Normal < OnTop < Harbour(Dock) < AboveHarbour < Menu (`tk/Action.cc:204-213`); raise/lower stay within layer. `wm/Workspaces.cc:573-647`. Map to wlr_scene trees, interleaved with layer-shell.
- [T] Raising a parent keeps transients above; lowering a transient stops at its parent. `:573-640`.
- [T] Transient inherits at least parent's layer. `wm/Client.cc:452-468`.
- [T] FullscreenAbove: fullscreen goes above dock; raising another window demotes it; re-raising restores. `wm/Workspaces.cc:843-919`, `wm/Frame.cc:1248-1256`.
- [T] TopIf/BottomIf/Opposite restack (`:937-1060`) [X — only client requests].

## 9. Placement
- [T] Ordered fallback list of models, e.g. `"CenteredOnParent Smart MouseNotUnder"`; per-app override. `wm/Workspaces.cc:466-571`, `wm/WinLayouter.cc:331-373`.
- [T] Models: Smart (first empty spot; Row/column, TopToBottom, LeftToRight, OffsetX/Y; jumps past blocking window) `WinLayouter.cc:92-192`; Centered; CenteredOnParent; MouseCentered; MouseTopLeft; MouseNotUnder (corner away from pointer) `:194-328`.
- Ignores desktop, fully maximized, fullscreen windows when finding space `:30-64`.
- [T] Skips heads with a fullscreen window above Normal; tries current head first then others; fallback top-left. `wm/Workspaces.cc:466-523`.
- [T] CurrHeadSelector Cursor | FocusedWindow (placement, dialogs, alt-tab list).
- [T] Initial geometry clamped to head minus reserved space unless rule-set. `wm/Frame.cc:165-171, 939-972`.
- [X] Honour client's own position (`:123-130`) — XWayland only.

## 10. Snapping, resistance, move, resize
- [T] Separate Attract and Resist distances for windows and for edges (defaults 5/5, 10/10). `data/config_system`, `wm/PDecor.cc:1525-1660`. Cheap, exact algorithm is ~100 lines. Head edges respect struts; honours Skip Snap.
- [T] EdgeSize "top bottom left right": invisible screen-edge zones that take mouse bindings; EdgeIndent reserves them. `wm/ManagerWindows.cc:612-750`, `wm/WindowManager.cc:389-474`. [A] implement in pointer handling, not windows.
- [T] Drag into edge → EnterMoving → WarpToWorkspace, window follows. `wm/MoveEventHandler.cc:187-218`, `wm/ActionHandler.cc:1060-1082`, `wm/Workspaces.cc:403-443`.
- [T] Status window shows `cols+rows+x+y` (cells for terminals) while moving/resizing. `wm/Frame.cc:577-583, 1653`, `wm/StatusWindow.cc:69-107`.
- [A] OpaqueMove/OpaqueResize off = outline drawn with server grab (`MoveEventHandler.cc`, `ResizeEventHandler.cc`). Grab is X11; outline could be a scene rect, low priority.
- [T] Resize without edge (Mod+drag) picks corner from pointer quadrant. `wm/ActionHandler.cc:926-981`. Resize clears fill/max state.
- [T] Keyboard move/resize mode with cancel restoring geometry. `wm/KeyboardMoveResizeEventHandler.cc:52-258`.
- [T] Move aborts safely if window dies (observer). `MoveEventHandler.cc:40-48`.
- Maximize: h/v independent, saved geometry, respects max-size hints, toggle syncs mixed state. `wm/Frame.cc:1089-1200`. [T]
- [T] MaxFill: grow until neighbouring windows. `:1435-1478`. GrowDirection `:1507-1538`.
- [T] FillEdge tiling-lite: N% of an edge; opposite direction restores. `wm/ActionHandler.cc:755-906`. (Some center cases use `head.x + gm.width`; check maths, don't copy.)
- [T] Shade keeps titlebar only. `wm/PDecor.cc:1311-1338`.
- [A] FullscreenDetect: client sizing itself to screen → fullscreen. `wm/Frame.cc:1780-1855`. XWayland only.
- [A] HonourAspectRatio, resize increments: XWayland size hints; xdg has only min/max.
- Bug (not verified): `Frame::getState` compares MaximizedHorz with client's Vert (`wm/Frame.cc:668`); `clearFillStateAfterResize` clears vert twice (`:975-984`).

## 11. Workspaces
- [T] Grid: N workspaces, WorkspacesPerRow (0 = one row). Left/Right stop at row edge, Prev/Next wrap within row, `…N` variants run across rows, Up/Down stop, PrevV/NextV wrap, Last, absolute or `ROWxCOL`. `tk/Action.cc:242-256, 265-320`, `wm/Workspaces.cc:293-401`.
- [T] BackAndForth: goto current = go to previous. `:224-233`.
- [T] Names from config, default number, runtime override via WmSet; published to pagers. `wm/Workspaces.cc:1085-1096`, `wm/Config.cc` getWorkspaceName. [A] ext-workspace-v1.
- [T] Indicator popup: grid + active name for N ms. `wm/WorkspaceIndicator.cc:49-233`, `wm/Workspaces.cc:270-291`.
- [T] Sticky windows; SendToWorkspace keepfocus.
- Global across heads (no per-output workspaces). Decide differently for Wayland if wanted.

## 12. Menus
- [T] `menu` file: `RootMenu`, `WindowMenu`, any number of named menus (`ShowMenu name`, case-insensitive); `Entry`, `Submenu`, `Separator`, `Icon`. `wm/ActionMenu.cc:202-295`, `wm/MenuHandler.cc:50-233`.
- [T] Entries run any action; window menu acts on the referenced window; title follows it (`wm/WORefMenu.cc`).
- [T] **Dynamic menus**: `Actions = "Dynamic cmd"`, run on each open, stdout = `Dynamic { … }`; env CLIENT_PID/CLIENT_WINDOW. `ActionMenu.cc:66-95, 321-396`. Synchronous: run async in a compositor, with timeout.
- [T] `COMMAND` for menus built once per load (workspace lists: `data/menu`, `data/scripts/pekwm_ws_menu.sh`).
- [T] Built-in lists: goto (frames), gotoclient, icon (iconified), decor, attach*; entries show `<ws>` and flags `* . ^ + - A`, client icons. `wm/FrameListMenu.cc:113-239`.
- [T] `_X` mnemonic in entry name. `wm/PMenu.cc:42-67, 280-296`. Number keys GotoItem.
- [T] Sticky menus; drag/titled like windows; configurable mouse events for Select/Enter/Exec; icon size limits per menu; menu opacity. `doc/configuration.md`, `wm/Config.cc:543-608`.
- [T] Opens under pointer, clamped to head; submenu flips left. `wm/PMenu.cc:1084-1126, 1275-1303`.
- [A] pekwm menus are WM windows: compositor draws them as scene nodes; needs own keyboard/pointer grab.

## 13. CmdDialog, search dialog, status window
- [T] CmdDialog: input is parsed as a WM action; if not, exec'd. `wm/CmdDialog.cc:59-88`. Window actions apply to the window focused when opened; opens over it.
- [T] Persistent history (unique, size, file, save interval) `wm/InputDialog.cc:732-800`; Tab completion of PATH programs, action names, state names, menu names `wm/Completer.cc:96-502`.
- [T] SearchDialog: live case-insensitive regex over titles, result list, Enter jumps (switch ws, deiconify, activate tab). `wm/SearchDialog.cc:59-189`, `wm/ActionHandler.cc:1374-1403`. Very cheap, high value.
- [A] Dialogs are internal: needs text input/rendering in compositor, or ship as layer-shell clients + IPC (cleaner).
- [T] Status window: move/resize geometry and grouping-drag label. `wm/StatusWindow.cc`.

## 14. Harbour (dockapps)
- [X] Swallows windows with initial_state Withdrawn / icon window (Window Maker dockapps). `wm/WindowManager.cc:1733-1747`, `wm/DockApp.cc:32-135`. No Wayland equivalent; XWayland-only and niche.
- [A] Ideas if a dock is ever wanted: edge, orientation, head, OnTop, MaximizeOver, hide toggle, size min/max, drag to slide, ordering rules. `wm/Harbour.cc:151-350, 484-644`. Better: leave to layer-shell panels.

## 15. EWMH / ICCCM / urgency
- Atoms `lib/X11.cc:96-184`. All [X] for native clients; needed only for XWayland (wlroots xwm surfaces them as events).
- Handled: _NET_SUPPORTED, supporting check, client list(+stacking), desktops (number, current, names, layout, geometry), workarea, active window, close, moveresize, restack, request frame extents, wm desktop, state (sticky, max, shaded, skip, hidden, fullscreen, above, below, attention), window type, strut (not strut_partial), icon, visible name, allowed actions atoms. `wm/WindowManager.cc:1540-1662`, `wm/Frame.cc:1858-2100`, `wm/ManagerWindows.cc:420-600`. Modal not supported (`wm/Client.cc:1643-1649`).
- ICCCM: WM_STATE, delete window else kill (`wm/Client.cc:1487-1510`), take focus, input hint, configure notify, Motif decor hints (`:987`), manager selection + `--replace` (`wm/ManagerWindows.cc:88-188`).
- [A] Wayland counterparts to implement: xdg-shell requests, xdg-activation (= ACTIVE_WINDOW), xdg-decoration (= Motif hints), foreign-toplevel + ext-workspace (= client list/desktops), layer-shell (= struts).
- [T] **Urgency**: per-client demands-attention (hint or state); frame counts them; frame switches to the theme's `ATTENTION` decor until activated/focused. `wm/Client.cc:600-612, 1752-1770`, `wm/Frame.cc:463-515, 620-640, 1998-2012, 2083-2092`, `wm/PDecor.cc:1343-1360`. Wayland: trigger from xdg-activation requests without valid focus.
- [T] Unique names "title #2", client id in title, trim string. `wm/Client.cc:1304-1345`, `wm/PDecor.cc:132-180`.
- [T] Multi-head: MoveToHead, per-head struts, `HonourRandr`. `wm/Frame.cc:987-1068`, `wm/ManagerWindows.cc:377-500`.

## 16. Session, restart, reload
- [T] Reload: action or SIGHUP; reloads config, theme, mouse, keys, autoprops, menus, harbour; only changed files. `wm/WindowManager.cc:476-551, 817-830`. ApplyOn Reload re-applies rules (`wm/Frame.cc:1554-1650`).
- [X] Restart re-execs; windows survive because X server holds them; frame id/order/active/decor/skip/title stored as `_PEKWM_*` properties (`wm/Client.cc:1028-1052, 356-379, 1955-1994`, `wm/WindowManager.cc:805-815`). A Wayland compositor can't restart without killing clients: make reload cover everything.
- [X] Launcher process supervises `pekwm_wm`; on crash offers restart dialog. `wm/pekwm.cc:75-165`. Same caveat; a crash loses clients in Wayland.
- [T] Clean exit preserves stacking order (`wm/WindowManager.cc:237-292`); on child helper death show a dialog (`:830-862`).
- No X session-management (XSMP) support seen. Saving layout across logins: not present.

## 17. Other notable
- [T] **Control CLI** `pekwm_ctrl`: run any action, focus, restack, list clients with state flags, over a client message. `ctrl/pekwm_ctrl.cc:29-145`, `wm/WindowManager.cc:1796-1869`. Wayland: unix-socket IPC using the same action parser — do early, helps testing.
- [A] `pekwm_panel`: widgets DateTime, ClientList, Text (vars/command output), Bar, Icon, Systray. `panel/`, `doc/pekwm_panel.md`. Separate client; use existing layer-shell panels.
- [A] `pekwm_sys`: time-of-day (dawn/day/dusk/night) theme variants, XSettings/DPI, monitor auto-config and save. `sys/`, `Sys` action. Day/night theme variant is worth it; rest is X11.
- [A] `pekwm_bg` wallpaper set by theme (`wm/WindowManager.cc:608-652`); Screen.ThemeBackground to disable. Wayland: scene rect/buffer, or layer-shell client.
- `pekwm_dialog` (message box), `pekwm_screenshot`, `pekwm_theme`/`pekwm_themeset.sh` (theme menu generator) [T: themes menu built by script].
- [T] Scale factor for all WM UI, runtime-adjustable (`WmSet Scale`). Wayland: per-output scale plus this.
- [T] Tests: system tests in Plux drive a real WM (`test/system/*.plux`); unit tests for parser/geometry/autoprops (`test/test_*.hh`).

## Suggested priority for TrinityWM
1. Frame/client split with tabs; action list + single parser shared by keys, mouse, menus, CLI.
2. Context-based mouse bindings; key chains.
3. Autoprops (app_id/title), placement fallback list, attract/resist snapping.
4. Menus (incl. dynamic), search dialog, grid workspaces, urgency decor.
