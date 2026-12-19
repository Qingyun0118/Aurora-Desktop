"""Isolated UI smoke test. No user setting or user launcher writes."""
from contextlib import nullcontext
import os
os.environ['GSETTINGS_BACKEND'] = 'memory'
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent.parent))
from tempfile import TemporaryDirectory
import desktop as desk
from picker import Window, Adw, Gio, Gtk, GLib

app = Adw.Application(application_id='local.aurora.Preview',
                     flags=Gio.ApplicationFlags.NON_UNIQUE)
result = []

def activate(app):
    window = Window(app, nullcontext)
    def check():
        try:
            assert len(window.cards) == 10
            assert window.get_width() > 0
            window.select(desk.image_path('totoro041'))
            assert window.label.get_label().endswith('田野与积云')
            window.change_mode()
            assert desk.mode() == 'dark'
            assert window.label.get_label().endswith('琪琪夜飞')
            window.change_mode()
            assert window.label.get_label().endswith('田野与积云')
            print('10 thumbnails, selection, switching and persistent pairing OK')
            result.append(True)
        finally:
            window.close()
            app.quit()
        return False
    window.present()
    GLib.timeout_add(850,check)

with TemporaryDirectory() as tmp:
    desk.ACTIVE = Path(tmp)/'test.json'
    pair = {k:desk.image_path(v).as_uri() for k,v in desk.DEFAULTS.items()}
    desk.save(desk.ACTIVE, {'root':str(desk.ROOT),'pair':pair})
    desk.restore_pair()
    app.connect('activate',activate)
    GLib.timeout_add_seconds(7, lambda: app.quit())
    app.run([])
    sys.exit(0 if result else 1)
