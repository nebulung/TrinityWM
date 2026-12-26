# SPDX-License-Identifier: GPL-2.0-or-later
project('trinitywm', 'c',
  version: '0.1.0',
  meson_version: '>=1.0',
  default_options: ['c_std=c11', 'warning_level=2', 'werror=false'],
)

add_project_arguments('-DWLR_USE_UNSTABLE', '-Wno-unused-parameter',
  language: 'c')

# Where themes are found besides ~/.config/trinitywm/themes: this source tree,
# so a build runs without installing, then the installed copy.
theme_dir = get_option('prefix') / get_option('datadir') / 'trinitywm/themes'
add_project_arguments(
  '-DTRINITYWM_SOURCE_THEMES="@0@"'.format(meson.project_source_root() / 'themes'),
  '-DTRINITYWM_INSTALLED_THEMES="@0@"'.format(theme_dir),
  language: 'c')
install_subdir('themes/smoke', install_dir: theme_dir)

# The system settings file, read before the user's own.
config_dir = get_option('prefix') / get_option('datadir') / 'trinitywm'
add_project_arguments(
  '-DTRINITYWM_SOURCE_CONFIG="@0@"'.format(
    meson.project_source_root() / 'config/trinitywm.conf'),
  '-DTRINITYWM_INSTALLED_CONFIG="@0@"'.format(config_dir / 'trinitywm.conf'),
  '-DTRINITYWM_SOURCE_QUIRKS="@0@"'.format(
    meson.project_source_root() / 'config/quirks.conf'),
  '-DTRINITYWM_INSTALLED_QUIRKS="@0@"'.format(config_dir / 'quirks.conf'),
  language: 'c')
install_data('config/trinitywm.conf', 'config/quirks.conf',
  install_dir: config_dir)

wlroots = dependency('wlroots', version: ['>=0.17.0', '<0.18.0'])
wayland_server = dependency('wayland-server')
xkbcommon = dependency('xkbcommon')
wayland_protocols = dependency('wayland-protocols')
cairo = dependency('cairo')
pangocairo = dependency('pangocairo')
libdrm = dependency('libdrm')
m = meson.get_compiler('c').find_library('m')

wayland_scanner = find_program(
  dependency('wayland-scanner', native: true).get_variable('wayland_scanner'),
  native: true,
)
wl_protocol_dir = wayland_protocols.get_variable('pkgdatadir')

xdg_shell_header = custom_target('xdg-shell-protocol.h',
  input: wl_protocol_dir / 'stable/xdg-shell/xdg-shell.xml',
  output: 'xdg-shell-protocol.h',
  command: [wayland_scanner, 'server-header', '@INPUT@', '@OUTPUT@'],
)

conf_lib = static_library('conf', 'src/conf.c')
theme_lib = static_library('theme', 'src/theme.c',
  dependencies: [cairo, m], link_with: conf_lib)
parts_lib = static_library('parts', 'src/parts.c', dependencies: cairo)
action_lib = static_library('action', 'src/action.c')
settings_lib = static_library('settings', ['src/settings.c', 'src/rules.c', 'src/place.c', 'src/snap.c'],
  dependencies: xkbcommon, link_with: [conf_lib, action_lib])

trinitywm = executable('trinitywm',
  ['src/trinitywm.c', 'src/frame.c', 'src/ctl.c', 'src/cairo_buffer.c',
   'src/popup.c', xdg_shell_header],
  dependencies: [wlroots, wayland_server, xkbcommon, cairo, pangocairo, libdrm,
    m],
  link_with: [conf_lib, action_lib, settings_lib, theme_lib, parts_lib],
  install: true,
)

trinitywm_ctl = executable('trinitywm-ctl', 'tools/trinitywm-ctl.c', install: true)

test('conf', executable('test_conf', 'tests/test_conf.c', link_with: conf_lib),
  args: [meson.project_source_root() / 'config/trinitywm.conf',
         meson.project_source_root() / 'themes/smoke/theme.conf'],
)

test('theme', executable('test_theme', 'tests/test_theme.c',
    dependencies: [cairo], link_with: [theme_lib, conf_lib]),
  args: [meson.project_source_root() / 'themes/smoke'],
)

test('parts', executable('test_parts', 'tests/test_parts.c',
    dependencies: [cairo], link_with: [parts_lib, theme_lib, conf_lib]),
  args: [meson.project_source_root() / 'themes/smoke'],
)

test('action', executable('test_action', 'tests/test_action.c',
  link_with: action_lib))

test('settings', executable('test_settings', 'tests/test_settings.c',
    dependencies: xkbcommon, link_with: [settings_lib, action_lib, conf_lib]),
  args: [meson.project_source_root() / 'config/trinitywm.conf'],
)

test('place', executable('test_place', ['tests/test_place.c', 'src/place.c']))
test('snap', executable('test_snap', ['tests/test_snap.c', 'src/snap.c']))
test('rules', executable('test_rules', ['tests/test_rules.c', 'src/rules.c', 'src/place.c'],
  link_with: conf_lib))

# A scripted Wayland client for the scripts in tests/wm. See tests/wm/README.md.
test_client_src = ['tests/wm/client.c']
foreach name, xml : {
  'xdg-shell': 'stable/xdg-shell/xdg-shell.xml',
  'xdg-decoration': 'unstable/xdg-decoration/xdg-decoration-unstable-v1.xml',
  'primary-selection': 'unstable/primary-selection/primary-selection-unstable-v1.xml',
  'keyboard-shortcuts-inhibit': 'unstable/keyboard-shortcuts-inhibit/keyboard-shortcuts-inhibit-unstable-v1.xml',
}
  test_client_src += custom_target(name + '-client-protocol.h',
    input: wl_protocol_dir / xml,
    output: name + '-client-protocol.h',
    command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'])
  test_client_src += custom_target(name + '-client-protocol.c',
    input: wl_protocol_dir / xml,
    output: name + '-client-protocol.c',
    command: [wayland_scanner, 'private-code', '@INPUT@', '@OUTPUT@'])
endforeach
test_client = executable('test_client', test_client_src,
  c_args: ['-Wno-missing-field-initializers', '-Wno-misleading-indentation'],
  dependencies: [dependency('wayland-client'), xkbcommon])

# The window manager itself, without a display. One Meson test for each test in
# the script, so they run side by side. See tests/wm/README.md.
python3 = import('python').find_installation('python3')
test_wm = files('tests/wm/test_wm.py')
foreach name : run_command(python3, test_wm, '--list',
    check: true).stdout().split()
  test('wm ' + name, python3,
    args: [test_wm, meson.current_build_dir(), name],
    depends: [trinitywm, trinitywm_ctl, test_client],
    suite: 'wm')
endforeach

# Stands in for a login session, so vt.sh can test Ctrl+Alt+F1 to F12 nested.
shared_library('vt_shim', 'tests/wm/vt-shim.c',
  dependencies: wlroots.partial_dependency(compile_args: true, includes: true))
