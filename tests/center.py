"""Run all settings pages with isolated XDG files and in-memory settings."""
from contextlib import nullcontext
from pathlib import Path
import sys
import unittest
import traceback

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from test_upgrade import isolated, d, u, themes, weather
from picker import Adw, Gtk, Gio, GLib, Window

app = Adw.Application(application_id='local.aurora.CenterTest', flags=Gio.ApplicationFlags.NON_UNIQUE)
passed = []
case = unittest.TestCase()
isolated(case)
u.install()
css = Gtk.CssProvider()
errors = []
css.connect('parsing-error', lambda _, s, e: errors.append((s.to_string(), str(e))))
css.load_from_path(str(u.CONFIG))
assert not errors, errors


def activate(app):
    try:
        win = Window(app, nullcontext, 'settings')
        win.present()
    except Exception:
        traceback.print_exc()
        app.quit()
        return
    center = win.center
    pages = iter(['settings','weather','dock','files','wallpapers','lock','backup'])
    def test():
        try:
            page = next(pages, None)
            if page:
                center.show(page)
                assert center.stack.get_visible_child_name() == page
                return True
            assert len(win.cards)==10 and len(center.colors)==8
            center.colors['pink'].emit('clicked')
            assert u.config()['accent']=='pink'
            center.modes['dark'].emit('clicked')
            assert d.mode()=='dark' and u.config()['accent']=='pink'
            center.glassy.set_active(False)
            assert u.CONFIG.exists() and u.IMPORT not in u.CONFIG.read_bytes() and u.BUTTONS_IMPORT in u.CONFIG.read_bytes()
            center.buttons.set_active(False)
            assert not u.CONFIG.exists()
            center.buttons.set_active(True)
            assert u.CONFIG.read_bytes() == u.BUTTONS_IMPORT
            center.lock_switch.set_active(False)
            assert not u.config()['lock']
            center.spins['light'].set_value(25)
            center.apply_panel()
            assert u.config()['light']==25
            center.select({'label':'示例'})
            assert weather.read(weather.city_path())['label']=='示例'
            center.forget()
            assert not weather.read(weather.city_path())
            center.dock_rows['peek'].set_active(False)
            center.dock_rows['preview_delay'].set_value(310)
            center.apply_dock()
            assert not u.config()['peek'] and u.config()['preview_delay']==310
            assert not center.dock_rows['peek_delay'].get_sensitive()
            center.dock_defaults()
            assert all(u.config()[key] == value for key,value in u.DOCK_OPTIONS.items())
            print('Seven pages, 10 wallpapers, 8 swatches, mode, panel, Dock, city, Glassy, lock and CSS passed')
            passed.append(True)
        except Exception:
            traceback.print_exc()
        win.close()
        app.quit()
        return False
    GLib.timeout_add(190, test)


app.connect('activate',activate)
GLib.timeout_add_seconds(9, lambda: app.quit())
app.run([])
u.rollback()
case.doCleanups()
sys.exit(0 if passed else 1)
