# Emerald theme format survey (static reading; nothing built or run)

Paths are relative to `.../scratchpad/src/emerald/`. `main`=src/main.c, `lib`=libengine/emerald.c, `themer`=themer/main.c.

## 1. The .emerald archive
- A gzip tar. Export: `tar -czf X.emerald -C ~/.emerald/theme/ --exclude=*~ ./` (themer:493-540), so members are `./name`, flat.
- Import (themer:449-491): name must end `.emerald`; `tar -xzf` into `~/.emerald/themes/<basename>/`. No member validation: a loader must reject absolute paths, `..`, links, subdirectories, huge entries.
- Activate (themer cb_load, ~343-448): delete every file in `~/.emerald/theme/`, copy every file of the theme there. System themes: `DATA_DIR/emerald/themes/<name>/`.
- Contents: `theme.ini`; `buttons.<name>.png` (§3); `pixmaps.<name>.png` (pixmap, zootreeves; §5-6); optional `theme.screenshot.png` (preview only, themer:98).
- Image file name = `<section>.<key>.png` (lib:66-72; written by libengine/themer.c ~438). Image paths are never stored in theme.ini; presence of the file is the setting.
- `~/.emerald/settings.ini` is user config, NOT in the archive.

## 2. theme.ini
GLib GKeyFile: `[group]`, `key=value`, `#` comment lines, case-sensitive, last duplicate wins. bool = true/false/1/0; int = decimal; float = string read with g_ascii_strtod (C locale); colour = `#rrggbb` (gdk_rgba_parse also takes names, rgb()). Alpha is a separate float `<key>_alpha` 0..1. Loaders: lib:74-165 (missing/bad int or bool leaves the old value).
Load order (main:5717-5838): `[engine]`, colours, engine group, common keys. Missing common keys keep the previous theme's value on reload; "default" below = fresh start (main:5932-5990).

### Common to all engines
| group | key | type | default | cite |
|---|---|---|---|---|
| engine | engine | string | `legacy` (also fallback if .so fails to load) | main:5789-5795, 5984 |
| engine_version | `<engine>` | string | themer only, "0.0.0" | themer:117 |
| theme | version, creator, description, theme_version, suggested | string | themer only (version = Emerald version; "Pre-0.8" if absent) | themer:149-190, 1037-1040 |
| titlebar | titlebar_font | Pango font string | `Sans Bold 12` | main:5802, 6147 |
| titlebar | min_titlebar_height | int px | 17 | main:5836, 5949 |
| titlebar | title_object_layout | string (§4) | `IT::HNXC` | main:5824, 5960 |
| titlebar | {active,inactive}_text (+_alpha) | colour | (1,1,1,1) / (.8,.8,.8,.8) | main:5797, 5965-5975 |
| titlebar | {active,inactive}_text_halo (+_alpha) | colour | black, .2 both | main:5798 |
| buttons | use_pixmap_buttons | bool | false | main:5803 |
| buttons | use_button_glow, use_button_inactive_glow | bool | false; read only if pixmap buttons | main:5806-5817 |
| buttons | {active,inactive}_button (+_alpha) | colour | white .8 / grey(.8) .8 (vector buttons) | main:5799 |
| buttons | {active,inactive}_button_halo (+_alpha) | colour | black .2 | main:5800 |
| buttons | vertical_offset, horizontal_offset | int | 1, 1 | main:5826-5827 |
| borders | top, left, right, bottom | int px | 4, 6, 6, 6 | main:5828-5831, 5939-5942 |
| extra_grab | top, left, right, bottom | int px | 0 (input-only margin) | main:5832-5835 |
| shadow | shadow_color | colour | black | main:5819 |
| shadow | shadow_opacity | float | 0.8 | main:5823, 5948 |
| shadow | shadow_radius | float | 15 | main:5822, 5947 |
| shadow | shadow_offset_x, shadow_offset_y | int | 0 | main:5820-5821 |

`[titlebar]` has no text alignment key: `title_text_align` is never loaded (0 = left; main:1809).
settings.ini only (ignore in a theme loader; main:5728-5783): [buttons] hover_cursor, use_button_fade, button_fade_{step,total}_duration, use_button_fade_pulse, button_fade_pulse_{min_opacity,wait_duration}, enable_tooltips; [titlebars] double_click_action, middle_click_action, no_scroll_shade; [decorations] use_decoration_cropping, blur_type. But the same GKeyFile object is then reloaded with theme.ini, so these come only from settings.ini.

### Engine groups
Notation: `C(x)` = `active_x`, `inactive_x` colours plus `active_x_alpha`, `inactive_x_alpha` (PFACS, include/libengine.h:13-17). `R4` = bools round_top_left/right, round_bottom_left/right (default true unless noted). Defaults are RGB,alpha as active/inactive.
Shared set `H` (legacy, oxygen, truglass, vrunner): C(window_halo) .8,.8/.7; C(window_highlight) 1,.8/.7; C(window_shadow) .6,.8/.7; C(separator_line) 0,0; C(contents_shadow) .6,.8; C(contents_highlight) 1,.8; C(contents_halo) .8,.8.

- **[pixmap_settings]** (engines/pixmap.c:432-486, defaults 488-525): C(outer), C(inner) .8,.5/.3; C(title_outer), C(title_inner) .8,.8/.6; R4; `top_radius`, `bottom_radius` float 5; `inactive_use_active_pixmaps` bool false; per image (11, §5), prefix `{active,inactive}_<img>_`: `use_scaled` bool false, `use_width` bool false, `width` float 0, `use_height` bool false, `height` float 0. UI shows `separator_line` but it is not loaded.
- **[legacy_settings]** (legacy.c:287-311, 313-362): C(outer), C(inner) .8,.5/.3; C(title_outer), C(title_inner) .8,.8/.6; H; R4; `radius` float 5.
- **[line_settings]** (line.c:213-217, 219-238): C(border) 0,1/1; C(title_bar) 0,.3/0.
- **[vrunner_settings]** (vrunner.c:456-495, 497-575): C(title_left), C(title_middle), C(title_right) .8,.8/.6; H; C(glow_inner) .9,.9; floats `{a,i}_color_contrast` .9, `_alpha_contrast` .9, `_curve_offset` 0, `_title_notch_position` .5, `_glow_radius` 7; bools `{a,i}_use_glow` false; R4; `radius` 5.
- **[oxygen_settings]** (oxygen.c:358-381, 383-430): C(base), C(glow), C(sides) .8,.5/.3; H; R4; `radius` 5.
- **[truglass_settings]** (truglass.c:423-451, 453-515): C(base) .8,.5/.3; C(upper_glow), C(lower_glow) .8,.8/.6; C(upper_title_glow), C(middle_glow), C(outer_glow) .8,.8; H; R4; `radius` 5; `glow_height` float 10.
- **[zootreeves_settings]** (zootreeves.c:1169-1237, 1239-1340):
  - colours: C(outer), C(inner) .8,.5/.3; C(title_outer), C(title_inner) .8,.8/.6; C(window_frame_halo) 1,1; C(window_highlight), C(window_shadow), C(separator_line), C(contents_shadow/highlight/halo) as H.
  - maximised: `outer_maximised_color`, `inner_maximised_color` (no prefix) 40.0 (clamps to white), `outer_maximised_alpha`, `inner_maximised_alpha` .5; `enable_maximised_colors` true.
  - bools: R4; `round_tri` true; `gradient_repeat_disabled_maximised` true; `enable_title_bar_dip`, `enable_bar_dip_button_part`, `enable_left_bar_dip`, `enable_left_bar_dip_lower_part`, `show_border_minimised` true.
  - floats: `frame_radius` 5, `titlebar_radius` 5, `window_gap` 15.
  - ints: `title_bar_dip_title_width` 500, `title_bar_dip_radius` 20, `title_bar_dip_button_width` 100, `minimised_border` 0, `left_bar_dip_radius` 7, `left_bar_dip_offset` 0.
  - `pixmaps_{titlebarpart,buttonpart,titlebar}_enabled` and `..._repeat_enabled` bools, false.
  - per state: `{a,i}_gradient_repeat_enabled` false, `_height` float 0, `_direction_vertical`, `_direction_diagonal` false.
  - `show_border_maximised` appears in files but is not loaded (always true).

defaults/theme/theme.ini is a vrunner theme that also carries the other engine groups; unused groups are ignored.

## 3. Buttons
Files `buttons.<n>.png`, n in (include/titlebar.h, b_types; index order):
`close, max, restore, min, help, menu, shade, unshade, above, unabove, sticky, unsticky, supermax`, plus `glow`, `inactive_glow`. Restore/unshade/unabove/unsticky replace max/shade/above/sticky when the window is in that state (main:1164-1168).

**State strip:** 6 equal columns, horizontal, left to right: active normal, active hover, active pressed, inactive normal, inactive hover, inactive pressed (enum states; get_b_state main:1136). Frame width = image_w/6, height = image_h (main:5510-5557). Drawn at natural size (1 image px = 1 px), no scaling. Missing file = 6×16×16 transparent (the button still takes space). For toggle pairs the slot size is that of the second image (restore, unshade...) because it loads last.
Default theme: 132×18 (22×18) close/max/restore/min; 114×15 (19×15) others; no supermax.

**Glow strips** (main:5559-5702): 12 equal columns in the b_types order close…unsticky (no supermax); separate active (`glow`) and inactive files; centred on the button (main:1686-1700), drawn over it on hover/fade. Sizes should match; else inactive is scaled to active. Default 456×30 (38×30).

With use_pixmap_buttons=false buttons are vector shapes (16×16 boxes) for close/max/restore/min/help only, coloured by `button`/`button_halo`.

**Placement** (no per-button coordinates): `title_object_layout`, `vertical_offset`, `horizontal_offset`.
- y = frame top (excluding shadow) + vertical_offset; height clipped at shadow_top+titlebar_height (main:1653-1684).
- A button the window doesn't support takes 0 width (main:2862-2890).

## 4. Title text and title-bar layout
**Layout string** (main:2825-2860, 2954-3035): letters `C` close, `N` minimise, `X`/`R` max/restore, `F` supermax, `H` help, `M` menu, `S` shade, `U`/`A` above, `Y` sticky, `D` on-bottom (unimplemented), `T` title, `I` icon; `(n)` = n px spacer; `:` moves to next of 3 sections (left:centre:right). Unknown letters take 0.
Widths: button = image frame width (18 if vector), title = text_w+2, icon = 18 (drawn 16×16).
Positions, with W = decoration width, ls/rs = left/right space (border+shadow), s0..s2 = section widths, o = offset of the item within its section:
- left: ls + o, where o starts at horizontal_offset
- centre: (W + ls − rs + s0 − s1 − s2)/2 + o
- right: W − rs − s2 + o, items shifted by −horizontal_offset (main:291-307, 3005-3033)

**Heights:** text_height = font ascent+descent; titlebar_height = max(text_height, min_titlebar_height) (main:5490-5508). Total top extent = borders.top + titlebar_height.
**Text:** x = title position above; y = frame_top + 2 + (titlebar_height − text_height)/2 (note: borders.top is not added). Halo = 2px stroke of the glyph path, then fill (main:1807-1831). Single line, truncated with "..." to W − ls − rs − s0 − s1 − s2 (main:3169-3222).
**Icon:** y = frame_top − 5 + titlebar_height/2.

## 5. Pixmap engine (engines/pixmap.c)
### Files
`pixmaps.<state>_<img>.png`, state = active|inactive, 11 `<img>` (pixmap.c:49-61): `top, top_left, top_right, left, right, bottom, bottom_left, bottom_right, title, title_left, title_right`. PNG only (cairo_image_surface_create_from_png).
`inactive_use_active_pixmaps=true`: inactive frame reads `active_*` files AND `active_*` per-image keys (471-485); colours stay `inactive_*`.

### Geometry (212-431)
x1,y1,x2,y2 = outer frame box without shadow (left_space−border.left etc.). L,R,B = borders; top = borders.top + titlebar_height; h = window-strip height (see Sides below).
cw = corner widths, default L/R, raised to top_radius/bottom_radius if that radius is larger and that corner is rounded. ch = top (top corners), B (bottom corners). Then `use_width`/`use_height` overrides.
| piece (draw order) | rectangle x, y, w, h |
|---|---|
| top_left | x1, y1, cwTL, chTL+1 |
| top | x1+cwTL, y1, (x2−x1−cwTL−cwTR), top+1 |
| top_right | x2−cwTR, y1, cwTR, chTR+1 |
| left | x1+L−wl, y1+chTL−1, wl, h+1−(chTL−top) |
| right | x2−R, y1+chTR−1, wr, h+1−(chTR−top) |
| bottom_left | x1, y2−chBL, cwBL, chBL |
| bottom | x1+cwBL, y2−B, (x2−x1−cwBL−cwBR), B |
| bottom_right | x2−cwBR, y2−chBR, cwBR, chBR |
| title_left | tx−wTL−1, y1, wTL+1, top |
| title | tx−0.5, y1, tw+0.5, top |
| title_right | tx+tw−1, y1, wTR+1, top |

tx = title text x (§4; −1 if no `T`), tw = text pixel width. If tw+wTL+wTR exceeds the top bar −10, all three are shrunk proportionally.
Override keys honoured: width on top_left, top_right, left, right, bottom_left, bottom_right, title_left, title_right; height on the four corners only.

### Tile or scale
Per image per state, `use_scaled` (134-150): true = stretch whole image to the piece rectangle; false = repeat at natural size with origin at the rectangle's top-left (so a too-big image is cropped). No nine-slice within an image. Nothing is resized from the image's own dimensions except the title caps.

### Compositing (103-178)
1. Pixmap painted with operator SOURCE (replaces what is underneath, shadow and earlier pieces included; title pieces replace the top bar), clipped to the piece rectangle, rounded at the outer corner for the four corner pieces (radius top_radius/bottom_radius; none when maximised).
2. Then a gradient OVER it: top row and title use title_inner→title_outer; sides and bottom use inner→outer. Corners radial, edges linear (lib:209-260).
3. Pixmap missing: top row/title pieces draw nothing (gradient skipped too); sides/bottom still draw the gradient.

### Sides are pre-stretched
`stretch_sides` is always true (engine_loader.c:37): the window area of the decoration surface is only normal_top_corner_space + bottom_corner_space + 2 px tall, both derived from the shadow size (main:3339-3343), and Compiz stretches that strip vertically (main:469-494). So left/right art is in effect a short slice stretched to full height; vertical tiling is not visible. Top and bottom rows are drawn at true width.

### Quirks a compatible loader must decide on
- title_left width is measured from the `title` image and title_right width from the `title_left` image (274-277); `title_right`'s own width is never measured. use_width overrides both (325-326).
- `pixmaps[BOTTOM-LEFT]` (= index −1, line 320) is an out-of-bounds read. By struct layout (inferred, not run) it lands inside title_outer's red value, so bottom_left takes its configured `width` (often 0) whenever that red ≠ 0, regardless of use_width.
- A title cap whose computed width is 0 but whose file exists still paints a 1px sliver.
Recommendation: implement the intent, not the bugs, and compare against real themes.

## 6. Other engines
All are code-drawn with cairo paths, rounded_rectangle and linear/radial gradients (lib:167-260); no images except zootreeves. All honour the common keys, buttons and text.
- **legacy** (legacy.c:78-285): gradient fill in 8 frame regions + title, then 1px halo/highlight/shadow strokes around frame and client. Needs fills, linear+radial gradients, stroke, clip.
- **line** (line.c:150-211): a solid stroke of width min(borders) and a flat title_bar fill; alpha 0 title bar clears the area and redraws shadow. Simplest: stroke, fill, CLEAR operator.
- **vrunner** (vrunner.c:224-455): legacy-like frame plus a title band split at title_notch_position with Bezier curves (cairo_curve_to), 3 colour zones, contrast-derived lower colours, optional radial glow.
- **oxygen** (oxygen.c:74-357): base colour plus layered "glow"/"sides" gradient passes; same primitives as legacy (mostly fill_rounded_rectangle).
- **truglass** (truglass.c:83-422): glass look from many stacked translucent gradients, glow bands of `glow_height`; same primitives.
- **zootreeves** (zootreeves.c:649-1168): custom arc paths (cairo_arc/arc_negative) with titlebar "dips", gaps, repeating (REFLECT) gradients, maximised colours. Optional images `pixmaps.titlebarpart.png`, `pixmaps.buttonpart.png`, `pixmaps.titlebar.png` (1218-1220): painted at natural size, REPEAT or NONE per `*_repeat_enabled`, never scaled; no active/inactive variants.

## 7. Shadows and extents
- Extents reported to Compiz: left/right/bottom = borders + extra_grab; top = borders.top + titlebar_height + extra_grab.top (main decor_update_window_property). Maximised with cropping: only the titlebar + top border remains.
- Shadow is generated, never an image: the engine draws a template decoration, its rectangle (inset by the shadow spaces) is blurred by a two-pass XRender Gaussian convolution, size = int(2·radius+2), sigma = radius/2, weights ×opacity×1.2 per pass, tinted shadow_color, offset by shadow_offset_x/y (main:5114-5180, 5183-5488). radius < ~0.5 → none.
- Space outside the frame: half = size/2 (≈radius+1); left = border + half − off_x, right = border + half + off_x, top = border + half − off_y, bottom = border + half + off_y, each at least the border (main:5236-5250). Corner slices use corner spaces (half±offset−3).
- The shadow is painted first as a 9-slice (main:879-1085), engine on top. Shadow pixels lie outside the input extents, so they are click-through.

## Mapping to TrinityWM (themes/reliquary/theme.conf, src/theme.c)
| Emerald pixmap concept | TrinityWM concept |
|---|---|
| active_/inactive_ image sets | Frame Focused/Unfocused |
| inactive_use_active_pixmaps | omit Unfocused |
| 8 separate frame images | one Frame picture + Slice: must be composed at import |
| per-image tile vs scale (use_scaled) | missing (nine-slice strips always stretch) |
| corner width/height overrides, per-corner sizes | Slice (one value per side; per-corner sizes missing) |
| borders L/R/B; borders.top + titlebar_height | Frame Border |
| title, title_left, title_right behind the text | partial: Titlebar picture + Slice + Width="Title"; follows centred/right text: missing |
| gradient tint over pixmaps (inner/outer colours) | missing (bake into PNG at import) |
| top_radius/bottom_radius clipping | missing (bake into alpha) |
| generated shadow (radius, opacity, colour, offset) | missing (painted into frame PNG with alpha; Border includes the room) |
| input extents / extra_grab | ClickThrough (alpha), Resize Outside/Inside |
| 6-state button strip | Normal/Unfocused/Hover/Pressed files; inactive hover and inactive pressed: missing |
| button glow strips, fade, pulse | missing |
| max/min/restore/shade/above/sticky/help/menu/supermax | missing (only Close works) |
| title_object_layout + offsets | missing (fixed Left/Right/Top per button; no flow layout) |
| icon (`I`) | missing |
| titlebar_font | Title Font |
| text / text_halo colours | Title Focused/Unfocused; halo missing |
| title position from layout section | Title Left/Right/Middle/Align |
| min_titlebar_height | Titlebar Height (fixed; not font-driven) |
| (no equivalent) | Frame MinimumSize, ImageScale |
| procedural engines | missing |

Importer note: TrinityWM's PNG alpha decides click-through, so a baked-in shadow needs ClickThrough above the shadow's peak alpha.

## Licences
- engines/{legacy,line,vrunner,oxygen,truglass,zootreeves,pixmap}.c: GPL v2 **or later** (header of each file).
- src/main.c, src/engine_loader.c, libengine/emerald.c, libengine/themer.c: GPL v2 or later.
- themer/main.c, include/*.h, engines/*_icon.h: no licence header (only COPYING = GPLv2 at the root). Under the project's "GPL-2.0-or-later only" README rule, don't adapt code from these without checking further.
- Licences of third-party themes and of defaults/theme art are not stated per file.
