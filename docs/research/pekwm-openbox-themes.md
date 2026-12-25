# Theme format survey: PekWM and Openbox (read from source; nothing built or run)

Paths are relative to scratchpad/src/pekwm and scratchpad/src/openbox.

## PekWM

**Files and syntax**
- A theme is a directory holding a `theme` file plus images. Optional variants `theme-<name>` (e.g. theme-dark) fall back to `theme` (src/tk/Theme.cc `getThemePaths`, `Theme::load`).
- Nested `Section = "name" { Key = "value" }`. Docs: doc/themes.md. Sample: data/themes/default/ (five variant files sharing one `template`).
- Blocks: `Decor = "NAME" {...}` (optionally grouped under `PDecor`), plus Menu, Dialog, Status, CmdDialog, WorkspaceIndicator, Harbour, Background, ColorMaps; `Version`.
- Decor parsing: src/tk/Theme.cc:319 (PDecorData::load). Missing textures, fonts and colours get solid defaults (:467-640).

**States**
- Titlebar, separator, border: Focused, Unfocused.
- Tab (window grouping), text background, font, font colour: Focused, Unfocused, FocusedSelected, UnfocusedSelected.
- Buttons: Focused, Unfocused, Pressed, Hover (`Hoover` accepted), Theme.cc:167-233. One Hover and one Pressed shared by focused and unfocused. No toggled and no disabled art.

**Buttons**
- No fixed set. Each is a `Left = "Name" {...}` or `Right = "Name" {...}` block with its own mouse actions (`"1" { Actions = "Close" }`), so any WM action can be a button. A block without actions is dropped.
- Laid out in file order from each end, at y=0, sized by the Focused texture (Theme.cc:248; src/wm/PDecor.cc:1672). No per-button offsets.

**Title**
- `Font` is `"TYPE#family:props#Justify#x y"` (Left/Center/Right plus shadow offset), src/tk/FontHandler.cc:80-230. Types: XFT, Pango, X11 and others.
- `FontColor = "#text #shadow"` per state.
- Height, HeightAdapt, Pad (four sides), PadAdapt (vertical centring).
- Long titles are cut in the middle; custom or user-set ones at the end (PDecor.cc:1375-1440).
- TextBackground: a texture drawn just behind the text, sized to it (PDecor.cc:1442).
- Tabs: WidthMin > 0 makes the titlebar a tab outside and above the border, sized to the text, capped by WidthMax %, WidthSymetric for equal tabs (PDecor.cc:2011, 2026, 1691). TitleAlignToSide aligns it to the side border.

**Borders and resize**
- Eight separate textures (four corners, four edges) per focus state (Theme.cc:503). Each texture's size sets that border's thickness.
- No separate handle or grip art: the border pieces are the resize areas.

**Textures** (src/tk/TextureHandler.cc:24-30, parsers from :196)
- `Empty`, `Solid colour [WxH]`, `SolidRaised fill light dark [width offset] [T B L R] [WxH]`, `LinesHorz|LinesVert size[%] colour... [WxH]` (stripes, no smooth gradient), `Image file#mode`, `ImageMapped colormap file` (recolours an image through a From/To table, Theme.cc:79).
- The default template also uses `LinesAngle` for Background; it is not in this registry.

**Images**
- PNG, JPEG, XPM. `#tiled` (default), `#scaled` (whole image stretched), `#fixed` (src/tk/ImageHandler.cc:22,58; PImage.cc:385). No nine-slice; the eight border pieces stand in for it.

**Shape and transparency**
- Alpha makes the frame shaped: border and title masks are combined with the X Shape extension (PDecor.cc:1487, 1802). Buttons too unless `SetShape = False` (:81-108).
- Image alpha is blended against what is drawn beneath within the decoration. This is 1-bit shape, not see-through to the desktop.

**Variants per window**
- Any number of named decors. Built-in names: DEFAULT, ATTENTION (urgent), TITLEBARLESS, BORDERLESS (PDecor.cc:1346), MENU, INPUTDIALOG, STATUSWINDOW, WORKSPACEINDICATOR.
- A window gets a decor from AutoProperty, TypeRules (window type) or DecorRules (title), or a toggle action (PDecor.cc:899; doc/autoproperties.md:109, 306). The default theme ships REMOTE and WARNING decors this way.

**Reuse**
- `$var = "..."` variables, `$_ENV`, X resources; `INCLUDE = "file"`; `COMMAND = "script"` (runs a program and parses its output) (src/lib/CfgParser.cc:687-717).
- `Define = "Name" {...}` templates pasted with `@Name`, later keys overriding (:720, :757). Enabled by `Require { Templates = "True" }`.
- `Require { Palette = "T" { Mode; Base; Brightness } }` generates colour variables from a colour scheme (src/tk/ThemeUtil.cc:91-195).

## Openbox

**Files and syntax**
- `<theme>/openbox-3/themerc` plus optional 1-bit `.xbm` masks; searched in ~/.themes then XDG data dirs (obrender/theme.c `loaddb`).
- X resource database: flat `dotted.key: value`, `!` or `#` comments, `*` wildcards (`window.active.button.*.bg`). Samples: themes/*.
- One big reader: obrender/theme.c:129 (RrThemeNew). Unset keys fall back to other keys (long fallback chains, :260-560). No format doc in the tree.

**States**
- `window.active.*` / `window.inactive.*` throughout.
- Buttons: unpressed, hover, pressed, disabled, toggled-unpressed, toggled-hover, toggled-pressed, each x active/inactive (theme.c:442-470; selection in openbox/framerender.c:35 on). Each can set background, image colour and mask, globally or per button.

**Buttons**
- Fixed set: close (C), maximize (M), iconify (I), shade (S), all-desktops (D), window icon (N), label (L).
- Order comes from the user's rc.xml `titleLayout` (e.g. NLIMC), not from the theme (openbox/config.c:717; layout openbox/frame.c:1180). Duplicates ignored; buttons that don't fit are hidden.
- All are one square size: label height - 2.
- Art: `close.xbm`, `close_hover.xbm`, `max_toggled.xbm` etc. (theme.c:1475 on): monochrome shapes tinted by `...image.color`. Small built-in defaults.

**Title**
- `window.label.text.justify` Left/Center/Right (theme.c:236). Text colour per focus state.
- `...label.text.font: shadow=y:shadowoffset=N:shadowtint=N` (negative tint = light shadow) (theme.c:620-700).
- Font family and size come from rc.xml, not the theme.
- `label.bg` is its own surface behind the text, or `Parentrelative`.
- Height is derived from the font plus `padding.width/height`.

**Borders, handle, grips**
- `border.width` and flat `border.color` per focus state; separate undecorated colour and width; title separator colour.
- `window.client.padding.*` and `window.client.color`: a band between border and client.
- Bottom handle (`window.handle.width`, 0 removes it) with its own surface, and two corner grips with theirs (theme.c:262, 552-555). Grip width fixed at 25 px.
- Sides are thin flat lines; resize zones are set up in the frame code and rc.xml contexts.

**Surfaces** (theme.c `parse_appearance`/`read_appearance`, about :1250-1420)
- `Solid` or `Gradient` (vertical, horizontal, diagonal, crossdiagonal, pyramid, splitvertical, mirrorhorizontal) or `Parentrelative`.
- `Flat` (optional 1 px `Border` + colour), `Raised` or `Sunken` with `Bevel1`/`Bevel2`; `Interlaced`.
- Keys: color, colorTo, *.splitTo, highlight, shadow, border.color, interlace.color.
- No pixmap textures anywhere in the theme; only the 1-bit masks.

**Shape and transparency**
- Frame is rectangles; shape only follows a shaped client (frame.c:275). No rounded corners, no alpha, no drop shadow.

**Variants**
- None in the theme format. Window type and hints only decide which parts appear (openbox/client.c:1827-1970): splash/desktop/dock get none, menu/toolbar lose iconify and maximize; rc.xml per-app `<decor>` and `keepBorder` can strip to border only.

**Reuse**
- No include or inheritance. Only `*` wildcards, built-in key fallbacks, and whole-theme fallback to the default theme (theme.c:150-170).

## Worth borrowing for TrinityWM
TrinityWM today: one whole-frame picture per focus state, nine-sliced; Close only; no shadow, variables or variants (src/theme.c:333-375).

1. Attention state for urgent windows (PekWM ATTENTION decor): an optional third frame/text set.
2. Named variants with fallback to the default (dialog, utility, borderless/titlebarless, maximized), writing only what differs.
3. Reuse for those variants: a `Variables` or inherit-from mechanism, or an include. Skip PekWM's `COMMAND`, which lets a theme run programs.
4. Title text shadow (offset plus colour with opacity).
5. Full button set with toggled state (maximize/restore) and disabled art; per focus state Hover/Pressed as optional keys with fallback (Openbox).
6. Tintable single-colour button glyphs as an easy alternative to painting every state (Openbox masks, using PNG alpha rather than XBM).
7. Tile-versus-stretch choice for the nine-slice strips (PekWM `#tiled`/`#scaled`), so ornament doesn't smear.
8. Colour variants of one theme: `theme-<name>.conf` files (PekWM), optionally with an image recolour map.
9. Lower priority: image-free solid/gradient fallback surfaces so a simple theme needs no art (Openbox); middle ellipsis for long titles; user-set button order.

TrinityWM is already ahead on nine-slice whole-frame art, click-through by opacity, explicit resize zones and title-hugging width (PekWM's tabs are the nearest thing).
