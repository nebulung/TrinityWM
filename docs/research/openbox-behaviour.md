# Openbox non-theme behaviour survey

Source: Openbox git (HEAD 3a2fbc6, 2026-06-03). Read only; nothing built or run.
Paths below are relative to it; bare `x.c` = `openbox/x.c`, `actions/x.c` = `openbox/actions/x.c`.

Marks: **[T]** take, **[A]** take but re-implement for Wayland, **[X]** X11-only / skip.

## Licences
- **GPL-2.0-or-later header:** all `openbox/*.c/*.h` surveyed (actions.c, client, config, dock, event, focus*, frame, keyboard, keytree, menu*, moveresize, mouse, openbox, ping, place*, popup, prompt, resist, screen, session, stacking, startupnotify, translate, window, group), `actions/if.c`, `obt/*` (except unittest_base.*, bsearch_unittest.c), `obrender/*`, `tests/*.c`, `tools/themeupdate`, `data/autostart/openbox-xdg-autostart`.
- **NO licence header:** every other `actions/*.c` (incl. `all.h`), `tools/obxprop/obxprop.c`, `tools/gdm-control`, `tools/gnome-panel-control`, `data/rc.xml`, `data/menu.xml`, the autostart/session scripts. Only the repo `COPYING` (GPL v2 text) covers them; no per-file "or later". Reimplement actions/obxprop from behaviour, don't copy.
- No file found with GPL-2-only wording.

## rc.xml (data/rc.xml; parsers config.c:1100-1207; schema data/rc.xsd)
Sections, each registered with its own parser and built-in default:
- `resistance` (config.c:1000): `strength` 10 (windows), `screen_edge_strength` 20. **[T]**
- `focus` (config.c:625): focusNew, followMouse, focusLast, underMouse, focusDelay, raiseOnFocus, unfocusOnLeave (xsd only, not in rc.xml), directionalDistanceWeight/AngleWeight (undocumented, default 1). **[T]**
- `placement` (config.c:655): policy Smart|UnderMouse (also `Random` parsed, place.c ignores it → Smart), center, monitor Primary|Active|Mouse|Any, primaryMonitor (1-based index|Active|Mouse). **[T]**
- `theme` (config.c:703): name, titleLayout `NDSLIMC`, keepBorder, animateIconify, windowListIconSize (16-96, undocumented), 6 font places. **[T]** behaviour knobs live outside the theme.
- `desktops` (config.c:806): number, firstdesk, names, popupTime (0=off). Startup defaults only. **[T]**
- `resize` (config.c:844): drawContents, popupShow Always|Never|Nonpixel, popupPosition Center|Top|Fixed + popupFixedPosition x/y (negative = from far edge, `Center`). **[T]**
- `margins` (config.c:687): top/bottom/left/right. **[T]**
- `dock` (config.c:888): position (8 + Floating), floatingX/Y, noStrut, stacking Above|Normal|Below, direction, autoHide, hideDelay, showDelay, moveButton. **[X]** see Dock.
- `keyboard` (config.c:495): chainQuitKey (C-g), keybind tree, rebindOnMappingNotify (undocumented). **[T]**
- `mouse` (config.c:529): dragThreshold (rc.xml 1, code default 8), doubleClickTime 500, screenEdgeWarpTime 400 (min 25, 0=off), screenEdgeWarpMouse, contexts. **[T]**
- `menu` (config.c:964): file (repeatable), hideDelay, middle, submenuShowDelay, submenuHideDelay (negative = never), showIcons, manageDesktops, separateIconic (undocumented). **[T]**
- `applications` (config.c:362): per-app rules. **[T]**
- Ideas:
  - one user file, XInclude namespace declared, system copy + `~/.config` override **[T]** simple, hand-editable.
  - modular "register parser per section" (config.c:1100) **[T]** keeps subsystems independent.
  - hardcoded fallback bindings so a missing config still works: A-Tab, S-A-Tab, A-F4 (config.c:1017) + full mouse set (config.c:1041); replaced wholesale when a `keyboard`/`mouse` section exists **[T]** never leaves the user stuck.
  - bad entries log and are skipped, not fatal **[T]**.
  - config validated against xsd at startup, user prompted on error (openbox.c:246) **[T]** errors visible without reading logs.

## Keyboard bindings
- Syntax `Mod-Mod-Key`: C, A, S, W(Super), M, H, Mod1-5, raw `0xNN` keycode (translate.c:25-160). **[A]** same syntax; resolve by keysym through xkbcommon, not keycode (Openbox resolves once to keycode).
- Chains: nested `<keybind>` or space-separated `key="W-a x"` (config.c:449-493; tree in keytree.c). **[T]** large keymap without modifier soup.
- Chain popup shows keys typed so far, after 1 s delay, top-left of primary (keyboard.c:79-109). **[T]** discoverability.
- Chain timeout 3 s (keyboard.c:262-269); chainQuitKey aborts (keyboard.c:243). **[T]**
- `chroot="yes"`: stay inside the chain until BreakChroot/quit key (keyboard.c:111-142, actions/breakchroot.c). **[T]** gives modal keymaps (resize mode etc.) for free.
- Per-binding `grab` and `repeat` (default no repeat) attributes (config.c:460-462, keyboard.c:257). **[T]** repeat flag; **[A]** `grab=no` → pass-through to client.
- Conflict (same key as leaf and prefix) detected and rejected (keyboard.c:155-167). **[T]**
- Any key binding closes open menus first (keyboard.c:259). **[T]**
- Rebind on keyboard layout change (keyboard.c:294-335). **[A]** automatic with keysym matching.
- Passive grabs on root window (keyboard.c:47-66). **[X]** compositor sees all keys; needs keyboard-shortcuts-inhibit support instead.

## Mouse bindings
- Events: Press, Release, Click, DoubleClick, Drag (config.c:586-597). **[T]** each context/button/event independently bindable.
- Buttons Left/Middle/Right/Up/Down (scroll)/ButtonN, with modifiers (translate.c:56-93). **[A]** scroll arrives as axis events, map to Up/Down with discrete accumulation.
- Contexts (frame.c:1345-1391): Frame, Client, Titlebar, Top, Bottom, Left, Right, TL/TR/BL/BRCorner, Icon, Iconify, Maximize, Close, Shade, AllDesktops, Desktop, Root, MoveResize, Dock. `name` takes a space-separated list. **[T]** the core of Openbox configurability.
- Context fallback when unbound: Root→Desktop, bottom corners→Bottom, buttons/top corners/Top→Titlebar (mouse.c:49-97). **[T]** fewer bindings to write.
- Geometry-aware contexts: maximized → titlebar corners act as the edge buttons (Fitts), no resize contexts; max-vert/shaded top edge = Titlebar (frame.c:1419-1463). **[T]** cheap, very nice.
- `Frame` = whole window incl. client, for A-drag move/resize (rc.xml:326-351). **[T]**
- Drag starts past dragThreshold; buttons can't be dragged (mouse.c:349-364). **[T]**
- Click = release inside the pressed window; DoubleClick = 2nd click, same button/window, within time and <8 px (mouse.c:282-319). Click actions also fire before DoubleClick. **[T]**
- Press on client passes the click through; replayed before windows move if possible (mouse.c:238-267). **[A]** just forward the event; X sync-grab replay is moot.
- Desktop/Root clicks, MoveResize context (scroll changes desktop while dragging, rc.xml:603). **[T]**

## Actions (registration actions.c:93-145; all in openbox/actions/)
Model:
- A binding/menu item holds a list, run in order (actions.c:330-397). **[T]** composable.
- Interactive actions (NextWindow, DirectionalCycleWindows) grab keyboard until modifier release; later actions are not run (actions.c:362-391). **[T]**
- Actions apply to the context's client (window under mouse / focused / menu's client). **[T]**

Full list with options:
- Execute: `command` (`execute` alias), `prompt` (confirm dialog), `startupnotify{enabled,name,icon,wmclass}`; `~` expansion; substitutes `$pid`, `$wid`, `$pointer` (execute.c:55-300). **[T]** ($wid → a compositor window id **[A]**).
- ShowMenu: `menu`, `position{x,y,monitor=mouse|active|primary|all|N}` (showmenu.c:35-115). **[T]**
- NextWindow / PreviousWindow: see Cycling. **[T]**
- DirectionalCycleWindows: `direction` (8 ways), dialog, bar, raise, panels, desktop, finalactions (directionalwindows.c:130-190). **[T]**
- DirectionalTargetWindow (same, non-interactive); legacy DirectionalFocus*/DirectionalTarget{North,...} (directionalwindows.c:94-130). **[T]** target only.
- Desktops: GoToDesktop `to`=N|last|current|next|previous|left|right|up|down (+north etc.), `wrap`; SendToDesktop same + `follow` (desktop.c:84-210). Legacy Desktop*/SendToDesktop* aliases (desktop.c:55-80). **[T]**
- AddDesktop / RemoveDesktop: `where`=last|current (+ *Last/*Current aliases) (addremovedesktop.c:23-50). **[T]**
- ToggleShowDesktop: `strict` (stay hidden even when a window is activated) (showdesktop.c:25-49). **[T]**
- ToggleDockAutoHide, RaiseDock, LowerDock (dockautohide.c, dock.c). **[X]** dock.
- Reconfigure; Restart `command` (swap in another WM) (restart.c); Exit `prompt`, SessionLogout `prompt` (exit.c). **[T]** reconfigure/exit; **[X]** restart (kills all clients on Wayland).
- Debug `string` (debug.c). **[T]** handy for testing bindings.
- If / ForEach / Stop (if.c): query keys shaded, maximized, maximizedhorizontal/vertical, iconified, fullscreen, focused, focusable, urgent, undecorated, omnipresent, desktop=current|other|last|N, activedesktop, title/class/name/role/type (`type`=pattern|regex|exact), monitor; several `<query target="focus">` ANDed; `then`/`else`; ForEach runs over all windows, `none` if nothing matched, Stop ends it (if.c:180-298, 341-512). **[T]** best idea here: scripting power (run-or-raise, "minimize others") without a language.
- Window: Focus (`here` = bring to this desktop, `stopInteractive`) (focus.c), Unfocus, FocusToBottom, FocusFallback; Raise, Lower, RaiseLower, ShadeLower, UnshadeRaise; Close, Kill; Iconify; Shade/Unshade/ToggleShade; Decorate/Undecorate/ToggleDecorations; ToggleFullscreen; ToggleOmnipresent. **[T]** all.
- Layer: ToggleAlwaysOnTop, ToggleAlwaysOnBottom, SendToLayer `layer`=top|above|normal|middle|bottom|below, SendToTop/Bottom/NormalLayer (layer.c:21-75). **[T]**
- Maximize/Unmaximize/ToggleMaximize `direction`=both|horizontal|vertical (+ *Full/*Horz/*Vert aliases) (maximize.c:27-70). **[T]**
- Move (interactive; keyboard mode if no button) (move.c); Resize `edge`=top|left|...|bottomright, else picked from pointer region (resize.c:30-200). **[T]** pointer-region corner picking.
- MoveResizeTo: x,y (`center`, negative, % or fraction), width,height (`client="yes"` = size excl. frame), monitor=current|all|next|prev|N; MoveToCenter (moveresizeto.c). **[T]** covers tiling-by-keybinding.
- MoveRelative x,y (px or %) (moverelative.c); ResizeRelative left,right,top/up,bottom/down, at least one size increment (resizerelative.c:40-100). **[T]**
- MoveToEdge `direction`; GrowToEdge `direction`, GrowToFill, ShrinkToEdge (movetoedge.c, growtoedge.c; search client.c:4373-4747). **[T]** keyboard tiling in a stacker.
- BreakChroot. **[T]**

## Per-application settings (config.c:195-437; apply client.c:909-1002)
Match (all given must match; glob `*` `?`): name (WM_CLASS instance), class, groupname, groupclass, role, title, type=normal|dialog|splash|utility|menu|toolbar|dock|desktop (config.c:374-406). Rules with no matcher ignored.
- **[A]** xdg_toplevel gives only `app_id` + `title` (+ parent); role/instance/group/type only for XWayland. Design matching with app_id/title first.
- All matching rules apply in file order; later non-default values override (client.c:921-962). **[T]** layering general → specific. Matched once at map only.
- Every property accepts `default` = leave alone **[T]**:
  - decor (bool), shade, iconic, fullscreen, maximized (bool|horizontal|vertical), focus (bool: force/deny focus on map), desktop (N|all), layer (above|normal|below), skip_pager, skip_taskbar. (config.c:218-348)
  - position `force`; x,y: N, -N (from far edge), `center`, %/fraction; monitor N|mouse|active|primary (config.c:226-258). Applies only if both x and y given; `force` overrides user-specified positions (place.c:454-469).
  - size width,height: N, %, a/b of monitor (config.c:260-283, place.c:304-335).
- Bug to avoid: width/height copied unconditionally, so a later matching rule without `<size>` wipes an earlier size (config.c:162-165).
- Window identity published for authoring rules: `_OB_APP_*` props (client.c:2556-2564), read with obxprop. **[A]** provide an IPC/CLI "list windows with app_id/title".

## Focus model
- Focus order = MRU list, iconic kept at end; new window inserted 2nd (focus.c:204-266). **[T]** used for fallback and Alt-Tab.
- focusNew (default yes); per-app focus overrides; transients of focused window get focus even with focusNew=no; `_NET_WM_USER_TIME=0` = don't focus (client.c:302-319). **[T]** / **[A]** (xdg-activation instead of user time).
- followMouse: enter focuses after focusDelay ms; raiseOnFocus (event.c:826-865, 2131); optional unfocusOnLeave with same delay (event.c:867-903). **[T]**
- underMouse off (default): enter events caused by WM moving/mapping windows are ignored, only real pointer motion refocuses (actions.c:466-503; client.c:435-485). **[T]** essential for sloppy focus; **[A]** trivial in a compositor: refocus on motion, not on scene change.
- Menu/dock/toolbar/splash types not click-focusable; desktop not enter-focusable (client.c:2895-2908). **[T]**
- Fallback after close/minimize: pointer window (if followMouse) → MRU on this desktop, not shaded → desktop window (focus.c:109-192). **[T]**
- Desktop switch: focusLast (default) = MRU, else under pointer (screen.c:557-604). **[T]**
- Modal child receives focus instead of parent (client.c:4072-4079); helpers/modals follow parent across desktops (client.c:4193-4225). **[T]** (xdg parent; xdg-dialog for modality).
- Nothing focused: focus parked on a support window so bindings work (focus.c:194-202). **[X]**

### Focus stealing prevention (client.c:743-905) **[A]** — the policy is good, inputs differ
- No launch time: relative in active group → last user time; relative in inactive group → now-1s; independent window → last user time.
- Other desktop: only if allowed and user-initiated.
- Refuse if user interacted after launch and within 1 s (OB_EVENT_USER_TIME_DELAY, event.h:29) and new window isn't a relative; also refuse app-initiated transients of unfocused parents.
- Refused → flash/urgent instead (client.c:496-501, 4181-4191).
- Wayland: xdg-activation tokens carry the serial/seat that replaces timestamps.
- `_NET_ACTIVE_WINDOW` timestamps/source not trusted; every request treated as user (event.c:1450-1485) — lesson: toolkits misreport.

## Stacking and layers
- Layers: desktop < below < normal < above < fullscreen < internal (stacking.h:30-39). **[T]** map to wlr_scene trees (+ layer-shell layers).
- Fullscreen layer only while it (or a transient) is focused, or focus is on another monitor/desktop or nowhere (client.c:2705-2732). **[T]** Alt-Tab over games works, multi-monitor keeps fullscreen.
- Docks: above, or normal if `below` (client.c:2711-2714). **[A]** layer-shell.
- Transients inherit at least parent's layer (client.c:2734-2801). **[T]**
- Raise keeps order: modals > direct transients > group helpers > window; raising a modal raises its parent (stacking.c:219-396). Lower pushes parents down too (stacking.c:374-395). **[T]**
- New unfocused window goes just under the focused one, else top; above its relatives (stacking.c:458-570). **[T]** no popping over work.
- Raise-if-occluded / lower-if-occluding (`RaiseLower`, restack TopIf/BottomIf/Opposite) (stacking.c:575-759). **[T]** action; **[X]** client restack requests.
- Temporary raise during cycling, then restore (stacking.c:119-163). **[T]** trivial with scene graph.

## Transients and groups
- WM_TRANSIENT_FOR; transient-for-root/none with a group = transient for the whole group; cycle guards (client.c:1420-1573). **[A]** xdg set_parent only; group logic **[X]** (XWayland only).
- dialog/toolbar/menu/utility are implicitly transient (client.c:1593-1657). **[A]**
- Iconify acts on top parent and all transients (client.c:3470-3534); desktop moves recurse (client.c:3809-3860). **[T]**
- Helper windows cycle only if their group is focused or has no other target (focus.c:279-358). **[X]** mostly.

## Placement
- Precedence: per-app position → dialog (centred over parents) / splash (centred on monitor) → UnderMouse → least overlap (place.c:471-508). **[T]**
- Smart = least overlap: candidate grid from all window edges + monitor edges, 4 anchor directions per point, cost = overlap area + 6000 per window hit; dock counted as obstacle (place_overlap.c:54-177,308-338; place.c:384-452). **[T]** small, self-contained, GPL2+; better than cascade.
- `center`: centre inside the free field found (place_overlap.c:245-298). **[T]**
- UnderMouse: centred on pointer, clamped to area (place.c:257-286). **[T]**
- Client-specified position: user-specified always honoured (unless force); program-specified honoured unless rule (place.c:454-469). **[X]** Wayland clients can't position toplevels; XWayland only.
- Monitor choice, scored: per-app > parent's > configured (primary/active/mouse) > primary > has group member on this desktop > on others; background windows skip "configured" and prefer group monitors (place.c:35-255). **[T]** (group → same app_id).
- Keep ≥10% on screen; dialogs/unpositioned forced fully inside; never push titlebar off top (client.c:1086-1204). **[T]**
- Oversized windows shrunk to the usable area (client.c:397-430). **[T]** send smaller configure; client may refuse.
- Buggy (0,0)-under-strut fix (client.c:358-372). **[X]**

## Move and resize
- Start: binding, menu, or client request `_NET_WM_MOVERESIZE` (moveresize.c:177-310; event.c:1486). **[A]** xdg_toplevel move/resize requests (validate serial).
- Edge resistance (not magnetic snap): window stops at an edge until pushed > N px past it. Windows: strength; monitor/strut edges: screen_edge_strength; corner-align once one axis catches; ignores `below`+skip_taskbar desklets; dock included (resist.c:30-208, resize 210-416). **[T]** ~400 lines, pure geometry, GPL2+.
- Two-tier monitor edges: usable area (struts) then physical edge (resist.c:186-202). **[T]**
- Dragging a maximized window's edge past edge-strength unmaximizes that axis, returns → remaximizes; Escape restores (moveresize.c:1019-1057, 346-364). **[T]**
- Escape cancels, Enter commits, to original geometry (moveresize.c:1082-1090). **[T]**
- Size increments / aspect ratios / half-increment start offset (client.c:3050-3237; moveresize.c:242-247). **[X]** xdg has min/max only; XWayland keeps them.
- Sync-request throttling with 2 s × 4 timeout (moveresize.c:271-308, 403-475). **[A]** wait for configure ack/commit, with timeout.
- Popup: WxH (logical cells for terminals), Center/Top/Fixed; "Always" also shows during move (x,y) (moveresize.c:111-175, 385-389, 456-460). **[T]**; "Nonpixel" meaningless without increments **[X]**. Bug: fixed-position bottom offset uses RECT_RIGHT for y (moveresize.c:141).
- Keyboard mode (moveresize.c:676-932) **[T]** full mouse-free operation:
  - move: arrows 8 px, Ctrl 1 px, Shift jump to next edge.
  - resize: first arrow picks the edge, then same axis grows/shrinks; Shift grows/shrinks to next edge; pointer warped along (**[A]** pointer warp is possible in a compositor).
- Edge warp: hold pointer at screen edge while moving → switch desktop (window carried; screen.c:606 moveresize_client), repeats at half rate, skips inter-monitor seams, optional pointer warp (moveresize.c:580-674). **[T]**
- drawContents=no (outline) exists in config only for resize redraw/sync. **[X]** skip.

## Desktops
- One global current desktop spanning all monitors (screen.c:606-738). **[A]** decide per-output vs global; per-output is the Wayland norm.
- Count/names from config at startup, then changeable by pagers/actions; unnamed → "desktop N" (screen.c:506-555, 1184-1229). **[T]**
- Grid layout (orientation, start corner, rows×cols) set by pager via `_NET_DESKTOP_LAYOUT`, default one row (screen.c:1135-1182). **[A]** put rows/cols in our config.
- Directional navigation with wrap, skips holes in grid (screen.c:992-1096). **[T]**
- "Last desktop" only recorded after ≥750 ms stay (screen.c:87, 629-694). **[T]** flipping through doesn't pollute it.
- Switch popup: name + mini pager grid, on every monitor, popupTime ms (screen.c:948-990; popup.c:391). **[T]**
- Add/remove desktop at end or current; windows shift and merge (screen.c:740-826). **[T]**
- Omnipresent windows (ToggleOmnipresent / desktop=all). **[T]**
- Show-desktop: two modes (until a window is shown / until toggled) (screen.c:1231-1323). **[T]**
- Pager/taskbar interop (screen.c:162-322). **[A]** ext-workspace (not in wlroots 0.17) + wlr-foreign-toplevel-management.

## Margins, struts, multi-monitor
- Usable area = monitor − (client struts + dock strut + config margins), per desktop, per monitor, partial ranges respected (screen.c:1428-1694). **[A]** layer-shell exclusive zones + config margins; wlr_output_layout.
- Struts capped at half the screen (screen.c:1492-1503). **[T]** a bad panel can't eat the display.
- Margins are plain config (config.c:687). **[T]** but they're applied to the outer bounding box, not per monitor; make ours per output.
- Area change reconfigures on-screen windows (screen.c:1505-1520). **[T]**
- "Which monitor" = largest overlap, else nearest (screen.c:1696-1838). **[T]** (wlr_output_layout helpers). Bug: screen_find_monitor uses the 1-based primaryMonitor index as 0-based (screen.c:1730-1743 vs 1874-1879).
- Active monitor = moving window's, else focused's, else pointer's (screen.c:1859-1867). **[T]**
- Maximize onto one monitor; struts chosen by window position (client.c:3087-3106). Fullscreen uses physical monitor. **[T]**
- `_NET_WORKAREA`, Xinerama probing (screen.c:1370-1426). **[X]**

## Menus (menu.c, menuframe.c, menu.xsd; data/menu.xml)
- Format: `<menu id label execute icon>`, `<item label icon><action/>...</item>`, `<separator label?>`; `<menu id="x"/>` references a defined menu; several files (menu.c:280-383). **[A]** same model; also allows importing users' menu.xml.
- Separator with label = header. **[T]**
- Pipe menus: `execute=` runs a command whose stdout is menu XML, on open, cached until the next top-level menu show; may nest (menu.c:136-186, 461-482). **[T]** dynamic menus for free — but Openbox runs it **synchronously** and freezes the WM (menu.c:167); run async with a timeout.
- Shortcuts: `_X` mnemonic, `__` literal, trailing `_` = none; else first alnum; duplicates cycle (menu.c:204-278; event.c:1835+). **[T]**
- Keyboard: arrows, Enter, Esc, Home/End; first item preselected when opened by key (menu.c:486-500; event.c:1835+). **[T]**
- Ctrl+select keeps menu open (menuframe.c:1301-1327). **[T]**
- Press-drag-release selects if held > hideDelay, quick click leaves it open (menu.c:502-515). **[T]**
- submenu show/hide delays; `middle` centres submenus; overflow → "More..." submenu (menu.c:628; menuframe.c:234-366, 676). **[T]**
- Icons via `icon=` (menu.c:303-314). **[T]**
- Built-in `client-menu` (client_menu.c:366-421): Send to desktop, Layer (top/normal/bottom), Restore, Move, Resize, Iconify, Maximize, Roll up/down, Un/Decorate, Close; unavailable entries disabled. **[T]**
- `client-list-menu` (submenu per desktop, client_list_menu.c) and `client-list-combined-menu` (one list, desktop headers, client_list_combined_menu.c): "Go there...", iconified shown in parentheses (optionally separated), icons, add/remove desktop. **[T]** taskbar-less window switching.
- Root menu on right-click desktop, window list on middle-click (rc.xml:593-601). **[T]**

## Dock (dock.c) 
- Swallows WindowMaker/BlackBox dockapps (WM_HINTS withdrawn + icon window) into one themed container (dock.c:138-200). **[X]** XEmbed-style reparenting; no Wayland equivalent (could only host XWayland dockapps; layer-shell panels replace it).
- Ideas worth keeping for any compositor-drawn bar: position/floating, orientation, autohide with show/hide delays, noStrut, stacking layer, drag-to-reorder with a chosen button (dock.c:234-560, 566-672). **[A]** only if TrinityWM grows a slit/dock.

## Window cycling (actions/cyclewindows.c, focus_cycle*.c)
- Options: dialog=list|icons|none, linear (map order vs MRU), bar (outline around target), raise (temporary), panels, desktop, hilite (urgent only), allDesktops, interactive, finalactions (default Focus, Raise, Unshade) (cyclewindows.c:64-124). **[T]** all.
- Release modifiers = commit; Escape = cancel; Enter when bound without modifiers (cyclewindows.c:184-233). **[T]**
- Candidates include minimized; skips skip_taskbar unless modal/urgent/dialog (focus.c:304-389; focus_cycle.c:126-132). **[T]**
- List updates live as windows open/close (focus_cycle.c:63-100). **[T]**
- Popup: centred on primary, width ≥320 and ≤ 1/3 screen, scrolling list or icon grid; iconified dimmed (focus_cycle_popup.c:394-706). **[T]**
- Target outline = 4 thin override windows (focus_cycle_indicator.c). **[A]** scene rects.
- Directional: score = distance·w + offset·w, +1e6 if >45° off; diagonals by rotating axes (focus_cycle.c:176-270). **[T]** tiny, GPL2+.

## EWMH / ICCCM / urgency
- Supported atom list screen.c:162-322 incl. FULL_PLACEMENT, FRAME_EXTENTS, REQUEST_FRAME_EXTENTS, MOVERESIZE, RESTACK, STARTUP_ID, SYNC, PING, PID, opacity. **[X]** native; **[A]** only what wlroots XWayland needs.
- ConfigureRequest, gravity, size hints, shape, colormaps, save-set, WM_Sn replace (event.c:1176; screen.c:89-160). **[X]** (XWayland subset aside).
- MWM hints remove decor/functions, never the iconify/maximize/close buttons (client.c:1827-1960). **[A]** XWayland; native = xdg-decoration. The **[T]** idea: per-type function/decoration masks so the UI greys what's impossible.
- Undecorate keeps border if keepBorder (client.c:1963-1970). **[T]**
- Urgency: WM_HINTS urgent or DEMANDS_ATTENTION → titlebar flashes every 600 ms until focused; off-desktop urgent window raised and made MRU-first (client.c:2061-2095, 3783-3807; frame.c:1694-1720). **[A]** trigger = refused/unfocused xdg-activation.
- Not responding: ping after close request (3 s interval, warn after 2) → title "[Not Responding]", dialog; End Process sends SIGTERM then SIGKILL, remote → disconnect (ping.c:39-41,68-165; client.c:3622-3781). **[A]** xdg_wm_base ping + wl_client_get_credentials.
- Remote hostname appended to title (client.c:2150-2234). **[X]**
- Startup notification: busy cursor, desktop of launch honoured (startupnotify.c:39-276; screen.c:1895). **[A]** pass XDG_ACTIVATION_TOKEN on Execute.
- Iconify animation toward icon geometry (frame.c:1815+). **[T]** (foreign-toplevel set_rectangle gives geometry).
- Internal WM dialogs are managed like windows (prompt.c:96, 405). **[A]** compositor-drawn modal.

## Session, restart, reconfigure, CLI
- `--reconfigure`/`--restart`/`--exit` message the running instance (`_OB_CONTROL`), SIGUSR2/SIGUSR1/TERM do the same (openbox.c:610-717, 492-515; event.c:794-801). **[A]** IPC socket + signals.
- Reconfigure = reload everything, windows untouched (openbox.c main loop 117-420). **[T]** (hot reload, keep old config on error).
- Restart = exec self/other WM (openbox.c:438-475). **[X]** would drop all Wayland clients.
- Flags: --replace, --config-file, --startup CMD, --debug, --debug-focus, --debug-session, --debug-xinerama (fake monitors) (openbox.c:530-717). **[T]** --config-file/--startup/--debug; fake outputs exist in wlroots already.
- XSMP session save/restore: geometry, desktop, state flags, stacking, focused; matched by sm id or command + name/class/role (session.c:410-683; client.c:1004-1073). **[X]** XSMP; **[A]** "remember window geometry" per app_id is the portable piece (xdg session-management protocol is the long-term route).
- Autostart: global + user shell script, then XDG autostart; `environment` file (data/autostart/). **[T]**
- Prompts before logout/exit (exit.c). **[T]**

## obxprop (tools/obxprop/obxprop.c, 354 lines, no header)
- xprop clone: `--id`, `--root`, click-to-pick, prints UTF-8 properties; used to find `_OB_APP_*` for rules. **[X]** the tool; **[T]** the idea: `trinitywm-ctl windows`/pick-a-window.
- tools/gdm-control, gnome-panel-control: DE helpers. **[X]**

## Worth stealing first
1. Bindings = context × button/event → list of actions, with context fallback.
2. If/ForEach actions and key chains + chroot.
3. Per-app rules, layered, `default` = leave alone.
4. Least-overlap placement, edge resistance, directional focus (small pure-geometry, GPL2+ files).
5. Focus stealing policy, "don't refocus on scene change", delayed last-desktop.
6. Pipe menus (async) and client-list menus.
