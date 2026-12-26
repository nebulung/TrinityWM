#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pass or fail tests for the window manager itself.

Usage: test_wm.py BUILD_DIR [TEST...]     run these tests, or all of them
       test_wm.py --list

Each test starts its own TrinityWM without a display (headless wlroots), opens
scripted clients, drives it with trinitywm-ctl and checks "trinitywm-ctl
windows". Every test also ends with a clean exit: status 0, no socket left
behind and nothing from a sanitizer in the log.
"""
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time
from collections import namedtuple

TIMEOUT = 10  # seconds; only a failing test ever waits this long
SCREEN = (1280, 720)  # what the headless backend creates
Window = namedtuple("Window", "id focused w h x y states app title")


class Failure(Exception):
    pass


def check(ok, message):
    if not ok:
        raise Failure(message)


def wait_for(what, ready):
    """Poll ready() until it returns something true, and return that."""
    end = time.monotonic() + TIMEOUT
    while True:
        value = ready()
        if value:
            return value
        if time.monotonic() > end:
            raise Failure("timed out waiting for " + what)
        time.sleep(0.02)


class Client:
    """One test_client. Its title and app id are its name."""

    def __init__(self, wm, name):
        self.name, self.wm = name, wm
        self.path = os.path.join(wm.dir, name + ".out")
        with open(self.path, "wb") as out:
            self.proc = subprocess.Popen([wm.build + "/test_client", name],
                stdin=subprocess.PIPE, stdout=out, stderr=out, env=wm.env)

    def lines(self):
        with open(self.path, errors="replace") as f:
            return f.read().split("\n")[:-1]

    def send(self, *commands):
        """Send commands and wait until TrinityWM has handled them all."""
        before = self.lines().count("synced")
        text = "".join(c + "\n" for c in commands) + "sync\n"
        self.proc.stdin.write(text.encode())
        self.proc.stdin.flush()
        wait_for("%s to run %s" % (self.name, commands),
            lambda: self.lines().count("synced") > before)

    def quit(self):
        self.proc.stdin.write(b"quit\n")
        self.proc.stdin.flush()
        check(self.proc.wait(TIMEOUT) == 0, self.name + " failed to quit")


class WM:
    def __init__(self, build, config=""):
        self.build = build
        self.dir = tempfile.mkdtemp(prefix="trinitywm-test.")
        self.config = os.path.join(self.dir, "test.conf")
        self.clients = []
        self.write_config(config)
        # Nothing of the user's: no display, settings, themes or layout.
        env = {k: v for k, v in os.environ.items()
            if not k.startswith(("WLR_", "XKB_", "TRINITYWM_")) and
            k not in ("DISPLAY", "WAYLAND_DISPLAY", "WAYLAND_SOCKET")}
        env.update(XDG_RUNTIME_DIR=self.dir, HOME=self.dir,
            XDG_CONFIG_HOME=self.dir + "/config", WLR_BACKENDS="headless",
            WLR_RENDERER="pixman", WLR_LIBINPUT_NO_DEVICES="1",
            ASAN_OPTIONS="detect_leaks=0")
        self.env = env
        self.log_path = os.path.join(self.dir, "log")
        with open(self.log_path, "wb") as log:
            self.proc = subprocess.Popen(
                [build + "/trinitywm", "-c", self.config],
                stdin=subprocess.DEVNULL, stdout=log, stderr=log, env=env)
        sock = wait_for("TrinityWM to start", self.find_socket)
        env["WAYLAND_DISPLAY"] = sock[len("trinitywm."):-len(".sock")]
        # The socket's file is there just before it takes connections.
        wait_for("TrinityWM to answer", lambda: subprocess.run(
            [build + "/trinitywm-ctl", "help"], env=env, capture_output=True,
            timeout=TIMEOUT).returncode == 0)

    def find_socket(self):
        check(self.proc.poll() is None, "TrinityWM exited while starting")
        for name in os.listdir(self.dir):
            if name.startswith("trinitywm.") and name.endswith(".sock"):
                return name
        return None

    def write_config(self, text):
        with open(self.config, "w") as f:
            f.write(text)

    def log(self):
        with open(self.log_path, errors="replace") as f:
            return f.read()

    def ctl(self, *request, fails=False):
        r = subprocess.run([self.build + "/trinitywm-ctl", *request],
            env=self.env, capture_output=True, text=True, timeout=TIMEOUT)
        check(r.returncode == (1 if fails else 0), "ctl %s: status %d: %s" %
            (request, r.returncode, (r.stdout + r.stderr).strip()))
        return r.stdout

    def action(self, text):
        self.ctl("action", text)

    def windows(self):
        """The windows by app id."""
        found = {}
        for line in self.ctl("windows").splitlines()[1:]:
            wid, focused, box, states, app, title = line.split("\t")
            w, h, x, y = map(int, re.fullmatch(
                r"(-?\d+)x(-?\d+)\+(-?\d+)\+(-?\d+)", box).groups())
            check(app not in found, "two windows called " + app)
            found[app] = Window(wid, focused == "focused", w, h, x, y,
                set() if states == "-" else set(states.split(",")), app, title)
        return found

    def client(self, name):
        c = Client(self, name)
        self.clients.append(c)
        return c

    def open(self, name):
        c = self.client(name)
        c.send("map")
        wait_for(name + " to open", lambda: name in self.windows())
        return c

    def filled(self, name):
        """Wait until a maximised window has redrawn at its new size."""
        def ready():
            w = self.windows()[name]
            # The frame takes some of the screen, but never leaves a wide gap.
            return w if (w.x >= 0 and w.y >= 0 and
                SCREEN[0] - 60 < w.x + w.w <= SCREEN[0] and
                SCREEN[1] - 60 < w.y + w.h <= SCREEN[1]) else None
        return wait_for(name + " to fill the screen", ready)

    def restored(self, name, before):
        wait_for(name + " to go back to its old size and place",
            lambda: self.windows()[name] == before)

    def focused(self):
        return [w.app for w in self.windows().values() if w.focused]

    def expect_focus(self, name, when):
        check(self.focused() == [name], "%s: focus should be on %s, is on %s" %
            (when, name, self.focused()))

    def expect(self, name, states, when):
        got = self.windows()[name].states
        check(got == set(states.split()), "%s: %s should be [%s], is [%s]" %
            (when, name, states, " ".join(sorted(got))))

    def finish(self, stop=True):
        """Exit, and check that nothing went wrong on the way."""
        if stop:
            self.proc.send_signal(signal.SIGTERM)
        try:
            status = self.proc.wait(TIMEOUT)
        except subprocess.TimeoutExpired:
            raise Failure("TrinityWM didn't exit")
        check(status == 0, "TrinityWM exited with status %d" % status)
        check(not [n for n in os.listdir(self.dir) if n.endswith(".sock")],
            "the control socket was left behind")
        for c in self.clients:
            try:
                c.proc.wait(TIMEOUT)
            except subprocess.TimeoutExpired:
                raise Failure(c.name + " outlived TrinityWM")

    def cleanup(self):
        for p in [self.proc] + [c.proc for c in self.clients]:
            if p.poll() is None:
                p.kill()
            p.wait()
            if p.stdin:
                try:
                    p.stdin.close()
                except BrokenPipeError:
                    pass


TESTS = {}


def test(config=""):
    def add(run):
        TESTS[run.__name__] = (run, config)
        return run
    return add


# ---- The basics -------------------------------------------------------------

@test()
def open_close(wm):
    one = wm.open("one")
    w = wm.windows()["one"]
    check((w.w, w.h) == (300, 200), "one is %dx%d, not 300x200" % (w.w, w.h))
    check(w.title == "one", "wrong title: " + w.title)
    wm.expect_focus("one", "one opened")
    two = wm.open("two")
    wm.expect_focus("two", "two opened")
    wm.action("Close")  # asks the app, which quits
    wait_for("two to close", lambda: "two" not in wm.windows())
    check(two.proc.wait(TIMEOUT) == 0, "two failed to quit")
    wm.expect_focus("one", "two closed")
    one.send("unmap")
    check(not wm.windows(), "a hidden window is still listed")
    one.send("map")
    wait_for("one to come back", lambda: "one" in wm.windows())
    one.quit()  # without being asked
    wait_for("one to go", lambda: not wm.windows())


@test()
def minimise_restore(wm):
    wm.open("one")
    two = wm.open("two")
    before = wm.windows()["two"]
    wm.action("Iconify")
    wm.expect("two", "iconified", "Iconify")
    wm.expect_focus("one", "two minimised")
    wm.action("ForEach iconified { Focus }")
    check(wm.windows()["two"] == before, "two came back different")
    two.send("min")  # the app's own button
    wm.expect("two", "iconified", "the app's request")


@test()
def maximise(wm):
    one = wm.open("one")
    before = wm.windows()["one"]
    wm.action("Maximize")
    wm.expect("one", "maximized", "Maximize")
    wm.filled("one")
    wm.action("Unmaximize")
    wm.restored("one", before)
    one.send("max")
    wm.expect("one", "maximized", "the app's request")


@test()
def fullscreen(wm):
    one = wm.open("one")
    before = wm.windows()["one"]
    one.send("full")
    wm.expect("one", "fullscreen", "the app's request")
    def covers():
        w = wm.windows()["one"]
        return (w.x, w.y, w.w, w.h) == (0, 0) + SCREEN
    wait_for("one to cover the screen", covers)
    wm.action("ToggleFullscreen")
    wm.restored("one", before)


@test()
def tabs(wm):
    wm.open("one")
    wm.open("two")
    wm.action("ForEach { ToggleMarked }")
    wm.expect("one", "marked", "ToggleMarked")
    wm.action("AttachMarked")
    wm.expect("two", "tabbed", "AttachMarked")
    wm.expect("one", "tabbed hiddentab", "AttachMarked")
    wm.action("ActivateClientRel 1")
    wm.expect("one", "tabbed", "the next tab")
    wm.expect("two", "tabbed hiddentab", "the next tab")
    wm.expect_focus("one", "the next tab")
    wm.action("Detach")
    wm.expect("one", "", "Detach")
    wm.expect("two", "", "Detach")


# ---- Reload and exit --------------------------------------------------------

@test()
def reload(wm):
    wm.open("one")
    wm.open("two")
    wm.action("Maximize")
    wm.filled("two")
    before = wm.windows()
    wm.ctl("reload")
    check(wm.windows() == before, "a reload with no changes moved something")
    wm.write_config('Rules { "app_id=one" { ApplyOn = "Reload" '
        'Layer = "Above" } }')
    wm.ctl("reload")
    wm.expect("one", "above", "a reload with a new rule")


@test()
def reload_modifier(wm):
    """A reload took TrinityWM's own WAYLAND_DISPLAY to mean it was nested."""
    wm.ctl("reload")
    mods = re.findall(r"Mod is (.*)", wm.log())
    check(mods == ["Super (Modifier)"] * 2, "Mod was %s" % mods)


GOOD = 'Rules { "app_id=two" { Layer = "Above" } }'


def reload_rejected(wm):
    before = wm.windows()
    out = wm.ctl("reload", fails=True)
    check("nothing changed" in out, "unexpected reply: " + out)
    check(wm.windows() == before, "the failed reload changed a window")
    wm.open("two")
    wm.expect("two", "above", "opened with the old settings")
    wm.write_config("")
    wm.ctl("reload")


@test(GOOD)
def reload_broken_settings(wm):
    wm.open("one")
    # One mistake throws out the whole file, its good parts too.
    wm.write_config('Rules { "app_id=two" { Layer = "Below" } }\n'
        'General { NoSuchKey = "1" }\nKeys {')
    reload_rejected(wm)


@test(GOOD)
def reload_broken_theme(wm):
    wm.open("one")
    theme = wm.dir + "/config/trinitywm/themes/broken"
    os.makedirs(theme)
    with open(theme + "/theme.conf", "w") as f:
        f.write('Titlebar { Height = "tall"\n')
    wm.write_config('General { Theme = "broken" }\n'
        'Rules { "app_id=two" { Layer = "Below" } }')
    reload_rejected(wm)


@test()
def exit_action(wm):
    one = wm.open("one")
    wm.open("two").send("popup 100 100")
    wm.open("three").send("min")
    one.send("unmap")
    wm.action("Exit")
    wm.finish(stop=False)


# ---- Bugs from section A of docs/fix-list.md --------------------------------

@test()
def reload_hidden(wm):
    """A1: a reload while a window is hidden freed the theme it still used."""
    one = wm.open("one")
    one.send("unmap")
    wm.ctl("reload")
    one.send("map")
    wait_for("one to come back", lambda: "one" in wm.windows())


@test()
def reload_opening(wm):
    """A1: the same, for a window that hasn't opened yet."""
    one = wm.client("one")
    one.send("unmap")  # the first commit, with nothing drawn
    wm.ctl("reload")
    one.send("draw")
    wait_for("one to open", lambda: "one" in wm.windows())


@test()
def next_window(wm):
    """A2: nothing brought back a window minimised from its own button."""
    wm.open("one")
    two = wm.open("two")
    two.send("min")
    wm.expect_focus("one", "two minimised")
    wm.action("NextWindow")
    wm.expect("two", "", "NextWindow")
    wm.expect_focus("two", "NextWindow")
    two.send("min")
    wm.action("PreviousWindow")
    wm.expect("two", "", "PreviousWindow")
    wm.expect_focus("two", "PreviousWindow")


def last_popup(wm, client, before):
    """Wait for a new popup position, and return its box on the screen."""
    def places():
        return [l for l in client.lines() if l.startswith("popup at")]
    wait_for("the popup", lambda: len(places()) > before)
    x, y, w, h = map(int, re.findall(r"-?\d+", places()[-1]))
    parent = wm.windows()[client.name]
    return parent.x + x, parent.y + y, w, h


def expect_on_screen(box, when):
    x, y, w, h = box
    check(x >= 0 and y >= 0 and x + w <= SCREEN[0] and y + h <= SCREEN[1],
        "%s: the menu is off the screen: %s" % (when, box))


@test()
def popup_edge(wm):
    """A5: menus near the right or bottom edge opened off the screen."""
    one = wm.open("one")
    one.send("max")
    w = wm.filled("one")
    one.send("popup %d %d" % (w.w - 40, w.h - 40))
    expect_on_screen(last_popup(wm, one, 0), "in the corner")


@test()
def popup_moved(wm):
    """A5: the same, when the app moves a menu that is already open."""
    one = wm.open("one")
    one.send("max")
    w = wm.filled("one")
    one.send("popup 100 100")
    box = last_popup(wm, one, 0)
    check(box == (w.x + 101, w.y + 101, 200, 150),
        "a menu with room to spare was moved: %s" % (box,))
    one.send("repos %d %d" % (w.w - 40, w.h - 40))
    expect_on_screen(last_popup(wm, one, 1), "moved to the corner")


# "quiet" joins without focus; "other" is meant to join a tagged frame.
RULES = '''Rules {
  "app_id=host"  { Group = "g" }
  "app_id=quiet" { Group = "g" Focus = "no"
                   CfgDeny = "Maximize" DisallowedActions = "Close" }
  "app_id=loud"  { Group = "g" }
  "app_id=other" { CfgDeny = "Maximize" DisallowedActions = "Close" }
}'''


def expect_own_rules(wm, client):
    client.send("max")
    check("maximized" not in wm.windows()[client.name].states,
        client.name + " maximised itself, against CfgDeny")
    wm.action("ForEach title=%s { Close }" % client.name)
    client.send()
    check(client.name in wm.windows(),
        client.name + " was closed, against DisallowedActions")


@test(RULES)
def tab_without_focus(wm):
    """A6: a tab that joined without focus was still the one shown."""
    wm.open("host")
    wm.open("quiet")
    wm.expect("host", "tabbed", "quiet joined")
    wm.expect("quiet", "tabbed hiddentab", "quiet joined")
    wm.expect_focus("host", "quiet joined")
    wm.open("loud")
    wm.expect("loud", "tabbed", "loud joined")
    wm.expect_focus("loud", "loud joined")


@test(RULES)
def tab_rules(wm):
    """A6: a window that joined a Group skipped most of its own rules."""
    wm.open("host")
    expect_own_rules(wm, wm.open("quiet"))


@test(RULES)
def tagged_rules(wm):
    """A6: a window that joined a tagged frame skipped all of its rules."""
    wm.open("host")
    wm.action("ToggleTagged")
    other = wm.open("other")
    wm.expect("other", "tabbed tagged", "other opened")
    expect_own_rules(wm, other)


@test()
def fullscreen_focus(wm):
    """Focusing a fullscreen window under another one crashed."""
    wm.open("game").send("full")
    wm.open("other")
    wm.action("ForEach title=game { Focus; Raise }")
    wm.expect_focus("game", "focusing it")
    wm.expect("game", "fullscreen", "focusing it")


@test(RULES)
def detach_focus(wm):
    """A tab keeps focus as it moves. The bug this once had needs a keyboard,
    so only tabs-detach.sh reproduces it."""
    wm.open("host")
    wm.open("loud")
    wm.open("third")
    wm.action("ForEach title=loud { Focus; Raise }")
    wm.action("Detach")
    wm.expect("loud", "", "Detach")
    wm.expect_focus("loud", "Detach")
    wm.action("AttachClientInNextFrame")
    wm.expect("loud", "tabbed", "AttachClientInNextFrame")
    wm.expect_focus("loud", "AttachClientInNextFrame")


# ---- Running them -----------------------------------------------------------

BAD_LOG = re.compile(r".*(AddressSanitizer|runtime error:|Assertion ).*")


def run_test(build, name):
    run, config = TESTS[name]
    wm = None
    error = None
    try:
        wm = WM(build, config)
        run(wm)
        if wm.proc.returncode is None:
            wm.finish()
    except (Failure, subprocess.TimeoutExpired, BrokenPipeError) as e:
        error = str(e)
    finally:
        if wm:
            wm.cleanup()
    if wm:
        bad = BAD_LOG.search(wm.log())
        if bad:
            error = "%s\n  %s" % (error or "TrinityWM's log:", bad.group(0))
    if not error:
        print("ok    " + name)
        shutil.rmtree(wm.dir)
        return True
    print("FAIL  %s: %s" % (name, error))
    if wm:
        print("  the end of the log, all of it in %s:" % wm.dir)
        for line in wm.log().splitlines()[-15:]:
            print("    " + line)
    return False


def main(args):
    if args == ["--list"]:
        print("\n".join(TESTS))
        return 0
    if not args or args[0].startswith("-") or \
            any(name not in TESTS for name in args[1:]):
        print(__doc__, file=sys.stderr)
        return 2
    results = [run_test(os.path.abspath(args[0]), name)
        for name in args[1:] or TESTS]
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
