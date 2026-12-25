# Theme format 2: proposal (not approved yet)

Status: a draft for review. Nothing here is built yet. The research behind it
is in `docs/research/`.

## Aims

1. **Format 1 still works.** Every format 1 theme, Reliquary included, loads
   unchanged. Format 2 adds keys and sections; it renames and removes none.
2. **Emerald themes load directly.** A user's own `.emerald` file, or a theme
   folder under `~/.emerald/themes/`, works without converting it by hand. The
   pixmap engine comes first.
3. **Ideas are borrowed, never code we can't use.** Openbox and the Emerald
   engines are GPL-2.0 "or later", so their code can be adapted. PekWM is
   study-only. The `themer/main.c` file and the `include/` headers have no
   licence header and are also study-only.

## 1. The renderer underneath: parts

Today a frame is one picture cut into nine pieces. Emerald builds a frame from
11 separate pictures per state, and each picture is either tiled or stretched.
Its three title pieces also follow the title text.

Proposal: the renderer draws a list of **parts**. A part is a picture with a
place on the frame, a fill mode (stretch or tile) and an optional anchor to
the title text.

- A format 1 nine-slice frame becomes nine parts.
- An Emerald pixmap theme becomes up to 11 parts.
- Click-through still follows the alpha of whatever was drawn, so the hit rules
  don't change.

This is the one structural change. Everything below is new keys on top of it.

## 2. New keys in the native format

```
Frame {
    # left top right bottom, for the four stretching strips. Tile repeats the
    # picture instead of stretching it, so ornaments don't smear.
    Fill = "Stretch Tile Stretch Tile"        # default: all Stretch
    Attention = "frame-urgent.png"            # optional third state, for urgent
                                              # windows; falls back to Focused
}

# Optional generated shadow. A shadow painted into the PNG still works.
Shadow {
    Radius  = "14"
    Colour  = "#00000099"
    Offset  = "0 4"
}

Title {
    Shadow    = "#000000aa 1 1"     # colour, then x and y offset. "none" = off
    Attention = "#ffd080"
}

Buttons {
    # New: Maximize, Minimize, Shade, Menu (the window menu), Sticky, Above.
    Maximize {
        Right = "60"  Top = "43"  Size = "20 20"
        Normal = "max.png"  Hover = "max-hover.png"  Pressed = "max-pressed.png"
        # Art for the toggled state (maximized, shaded, ...), each optional:
        Toggled = "restore.png"  ToggledHover = "restore-hover.png"
        ToggledPressed = "restore-pressed.png"
    }
    Close {
        # Instead of separate files, one strip in Emerald's order: six equal
        # frames side by side, focused normal/hover/pressed, then unfocused
        # normal/hover/pressed.
        Strip = "close-strip.png"
    }
}

# Variants: a window of this kind uses the sections given here and the main
# theme for everything else.
Variant Dialog     { Buttons { Maximize { } } }   # empty block = no Maximize
Variant Maximized  { Frame { Focused = "frame-max.png"  Border = "0 26 0 0" } }
Variant Borderless { Frame { Border = "0 0 0 0" } }
```

New states, all optional and falling back to existing ones:

- `UnfocusedHover` and `UnfocusedPressed` fall back to `Hover` and `Pressed`.
- The `Toggled*` states fall back to `Normal` and its states.

Left out on purpose:

- **Gradients and bevels.** Openbox-style code-drawn surfaces would add a
  second drawing language. Pictures can carry gradients.
- **Includes, variables and `COMMAND`.** PekWM's `COMMAND` runs programs from a
  theme. Variants already cover the reuse we need.
- **Button order set by the user.** It belongs in the config, not the theme,
  and it can wait.

## 3. Emerald support

- **Finding themes:** themes are folders in `~/.emerald/themes/<name>/`, plus
  `.emerald` files placed in `~/.config/trinitywm/themes/`.
- **Archives:** a `.emerald` file is unpacked into a cache folder. The unpacker
  is our own, using libarchive. It only takes plain files with simple names,
  with no folders, links, `..` or absolute paths, and limits on size and file
  count. It is never `tar` on the command line.
- **`theme.ini`:** read with GLib's GKeyFile, as Emerald does. These keys map to
  ours:
  - borders → Border
  - titlebar font, text and halo → Title (the halo becomes the title shadow)
  - shadow → Shadow
  - min_titlebar_height → Titlebar Height
- **Pixmap engine:** the 11 pictures become parts, with Emerald's tile or scale
  choice for each. The title pieces follow the text. The gradient tint and the
  rounded corners are drawn as Emerald draws them; that code is adapted from
  `engines/pixmap.c` and `libengine/emerald.c` (both "or later").
- **Known Emerald bugs:** we follow the intended behaviour, not the bugs (wrong
  widths for the title caps and the bottom-left corner). We then compare the
  result against real themes.
- **Buttons:** the 6-frame strips, with Restore, Unshade and the rest as
  toggled art. Emerald's `title_object_layout` string (for example `IT::HNXC`)
  places them. Glow is supported if cheap, otherwise skipped. Fades are
  skipped.
- **Other engines:** for now a theme naming an engine other than pixmap gets a
  plain frame and a log line. Line and legacy are small enough to add later.

## 4. Questions for you

1. Is the **parts** renderer the right core change? The other way is to convert
   Emerald themes into nine-slice pictures at load time. That's simpler, but
   tiled edges and the title pieces that follow the text would be lost.
2. Should the **generated shadow** come now, or stay painted into the PNG?
   Emerald themes have no shadow pictures, so they would need one.
3. Do we want **variants by window kind** (Dialog, Maximized, Borderless)? Or
   is "Maximized" enough for now?
4. **Selecting a theme:** should config say `Theme = "emerald:Name"`, or should
   one name search both kinds? This changes the config format, so it's your
   call.
5. Should button art support both **strips and separate files**, or only one?
