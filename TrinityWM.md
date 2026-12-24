# TrinityWM: brief for Claude

Paste this into Claude Code on the Linux Mint laptop, in a new empty folder
with its own git repository.

---

We're starting a new project: **TrinityWM** (working title — always use the
full name, never shorten it to "Trinity"; that already means the Trinity
Desktop Environment), a Wayland compositor / stacking window manager built
on wlroots, in C.

## What it is

An independent successor to three X11 projects, combining:

- **PekWM**, the soul: config format feel, autoproperties, keybindings,
  grouping/tabbing, pixmap themes.
- **Emerald** (Compiz decorator), the glass: window frames as PNG images
  with real alpha transparency. Theming freedom is the point.
- **Openbox**, the wisdom: mature stacking behaviour and, later, support
  for Openbox themes (themerc + XBM masks).

It is NOT a fork. Do not copy or closely paraphrase code from PekWM,
Openbox or Emerald, and don't open their source. Work from their
documentation, their config and theme formats, and observed behaviour.
Describe it as an "independent implementation", not "clean-room". Credit
all three in the README.

The licence is **not yet chosen** — MIT and GPL are both candidates. Ask me
before adding a LICENSE file or stating a licence in the README; don't
assume MIT. If you reuse tinywl code rather than only its structure, check
and note tinywl's own licence. Existing Openbox and Emerald themes have
their own licences: load them one day, but don't bundle them.

## Before writing any code

1. Check the Mint release and which wlroots development package it offers
   (the package name may be versioned, e.g. `libwlroots-0.17-dev`).
2. Use the packaged version if it is 0.17 or newer. If it is older, stop
   and explain the options — including upgrading Mint or building wlroots
   into a local prefix; don't replace system libraries.
3. Fetch the tinywl source from the matching wlroots release tag. Don't
   mix examples or API calls from other releases.
4. Record the wlroots version, the dependencies and the build commands in
   the README.
5. Tell me which packages need installing and why before installing them.
6. Check which suitable test applications are already installed (see
   "Done when") and propose them; don't install test apps without asking.

Then give me a short plan for the milestone as a list of small commits, and
wait for my go-ahead. The plan must include, for my approval before you
write parsers for them:

- a draft of the config file format,
- a draft of the `theme.conf` manifest format,
- the proposed default modifier key for nested use, and how we'll verify
  Cinnamon doesn't grab it,
- the proposed test applications.

The config and theme formats are TrinityWM's public surface. I theme
window managers; I get a say in these formats before they're code.

## First milestone (keep it this small)

1. **A working compositor first.** Start from tinywl's structure, built
   with Meson. Get it running before adding features.
2. **Runs nested** in a window inside my current Cinnamon session (the
   default way to develop).
3. **Basic window management.** Open, move, resize, focus and close
   windows. Click to focus, raise on focus. Keyboard input and a visible
   cursor must work. Respect client minimum/maximum size hints.
4. **Server-side decorations.**
   - Prefer them, and negotiate through xdg-decoration.
   - Also support the older KDE server-decoration protocol, if this
     wlroots version provides it, since some GTK3/Qt apps use that
     instead. (Modern GTK/libadwaita headerbar apps may still refuse.)
   - A client that insists on its own titlebar, or never negotiates, gets
     no frame from us. Never show two titlebars.
5. **Frames from PNGs with alpha**, assembled nine-slice style:
   - four corners that never distort, and stretchable edges
   - separate titlebar artwork
   - button images with states (normal, hover, pressed)
   - title text, updating when the client changes its title
   - focused and unfocused frames may differ
   - **Close button only** in this milestone. The theme format may
     reserve names/positions for future buttons, but the example theme
     must not show dead minimize/maximize buttons.
6. **Hit testing must respect the artwork, not assume a rectangle.**
   Asymmetric and partly transparent frames are the point of the project.
   Default rule: fully transparent frame pixels pass clicks through,
   except in the titlebar, on buttons, and in resize zones. Resize zones
   have a minimum grabbable width even where the artwork is thin or
   transparent; the manifest can widen them. A button press released
   outside the button cancels. If you think this rule is wrong, say so in
   the plan rather than silently doing something else.
7. **A manifest per theme** (`theme.conf`) controlling frame dimensions,
   titlebar height, button size and placement, title alignment, text
   colour and font, and resize-zone widths. It also names the image
   files: no hardcoded asset filenames in compositor code. Themes are
   looked up in `$XDG_CONFIG_HOME/trinitywm/themes/<name>/` (falling
   back to `~/.config/...`), then in the bundled themes. A missing or
   broken asset logs a warning and falls back; it must never crash the
   compositor.
8. **A small config file** in `~/.config/trinitywm/`: theme name,
   terminal command, the modifier key, and keybindings for opening a
   terminal, closing a window and quitting. Plain text in the PekWM
   spirit. A missing or invalid config falls back to defaults.
9. **One example theme**, dark glass, with artwork we make ourselves.
   Include the script that generates the artwork in the repo, not just
   the PNGs.

"Glass" in this milestone means **real transparency only**. Blur behind
frames is wanted later, but wlroots' scene graph doesn't provide it, so
don't attempt it now.

Cinnamon catches some shortcuts before a nested window sees them. The
modifier must be configurable, and the nested default must be one we have
actually verified works, not one assumed to work.

### Done when

- It builds from a clean checkout using only the README's instructions.
- Nested, I can open two terminals that accept server-side decorations,
  type in them, then move, resize, focus, raise and close them.
- Frames show correct transparency over the background and over other
  windows, and corners stay undistorted at any size.
- Clicks pass through fully transparent frame areas; edges and corners
  still resize reliably.
- Close-button hover and pressed states work; releasing outside cancels.
- Changing only theme files changes the frame's sizes, button arrangement
  and artwork after a restart.
- Deleting any one theme image doesn't crash it.
- An app with its own titlebar doesn't get a second one, and its menus /
  popups open in the right place.

### Stretch, after nested mode passes

- Start it once as a real session from a TTY, with written quit and
  recovery instructions agreed with me first. This is a smoke test, not a
  gate on the milestone.

## Structure

Keep decoration rendering separate from window management: a clear
boundary, not a framework. Let the rest of the structure emerge from the
code.

- **Suggested drawing route:** compose each frame into a buffer with
  Cairo, with Pango for the title text, then let the wlroots scene graph
  place it around the window. Cache the loaded PNGs; redraw only when
  size, title, focus, button state or output scale changes.
- **A frame is its own object that holds a window**, not a set of fields
  on the window. In this milestone it always holds exactly one. Grouping
  later means a frame holding several. Don't build any grouping now.
- **The theme loader returns a complete theme object** that could be
  swapped for another, so reloading without a restart is possible later.
  Don't implement reloading yet.
- **Don't assume every window is an xdg-shell window** throughout the
  code, so XWayland can be added without a rewrite. XWayland itself
  isn't required now; include it only if it is nearly free.

## Not in milestone one

Minimize, maximize, Alt+Tab, autoproperties, grouping, Openbox themes,
blur, theme reloading, panels/layer-shell, virtual desktops,
multi-monitor polish, animations.

The most important of these for later, in order: autoproperties,
grouping, Openbox themes.

## Rules

- Fun and themeability outrank completeness. A beautiful frame on a
  minimal compositor beats a complete compositor with ugly frames.
- Themes are first-class: custom PNG artwork, unusual button arrangements
  and asymmetric frames, all without modifying C code.
- Keep the code readable; I am learning as we go. Explain decisions, and
  any Wayland or wlroots idea the first time it matters.
- Small commits, each one building and running.
- Test nested before asking me to try a real session.
- Ask me about open design questions rather than assuming — especially
  the licence, the config format and the theme format.

## Start here

Do the "Before writing any code" checks. Then give me the plan described
there, and wait for my go-ahead.

## Environment

Linux Mint laptop, Cinnamon desktop.
