"""No user files, real system selections or persistent desktop settings."""
import hashlib
import os
os.environ['GSETTINGS_BACKEND'] = 'memory'
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
import desktop as d
import upgrade as u
import gdm_admin as admin
import gdm
import weather
import themes


def isolated(test):
    work = TemporaryDirectory()
    test.addCleanup(work.cleanup)
    root = Path(work.name)
    for obj, fields in [
        (d, dict(DATA=root/'share', APPS=root/'share/applications', STATE=root/'state',
                 ACTIVE=root/'state/active.json', extensions=lambda: [d.EXT, d.DOCK_EXT])),
        (u, dict(CONFIG=root/'gtk-4.0/gtk.css')),
        (weather, dict(CACHE=root/'weather.json')),
        (themes, dict(TARGET=root/'build')),
    ]:
        override = patch.multiple(obj, **fields)
        override.start()
        test.addCleanup(override.stop)
    pair = {k:d.image_path(v).as_uri() for k,v in d.DEFAULTS.items()}
    d.save(d.ACTIVE, dict(root=str(d.ROOT), pair=pair, backup='v1', files={}))
    d.update({**d.theme_values('light'), d.SHELL: {u.EXT_KEYS[0]: ['original', d.EXT],
                                                   u.EXT_KEYS[1]: []}})
    d.restore_pair()
    return root


class UpgradeTest(unittest.TestCase):
    def setUp(self):
        self.root = isolated(self)

    def test_upgrade_and_rollback(self):
        before = d.snapshot({**d.theme_values('light'), d.SHELL: u.EXT_KEYS, u.WM:['button-layout']})
        existing = b'/* existing user rules */\n'
        d.atomic(u.CONFIG, existing)
        u.install()
        first = u.config()
        u.install()
        self.assertEqual(first, u.config())
        self.assertEqual(u.CONFIG.read_bytes(), u.IMPORT + u.BUTTONS_IMPORT + existing)
        u.configure(glassy=False, lock=False)
        self.assertNotIn(u.LOCK, d.get(d.SHELL, u.EXT_KEYS[0]))
        self.assertEqual(u.CONFIG.read_bytes(), u.BUTTONS_IMPORT + existing)
        u.configure(buttons=False)
        self.assertEqual(u.CONFIG.read_bytes(), existing)
        u.configure(glassy=True, buttons=True, lock=True, light=42, dark=65, logo=False)
        self.assertEqual(u.CONFIG.read_bytes(), u.IMPORT + u.BUTTONS_IMPORT + existing)
        self.assertEqual(d.get(d.USER_THEME, 'name'), 'Aurora2-Light-B')
        shell_css = (themes.TARGET / 'Aurora2-Light-B/gnome-shell/gnome-shell.css').read_text()
        self.assertIn('rgba(22, 32, 51, 0.42)', shell_css)
        self.assertIn('transition-duration: 0ms !important;', shell_css)
        for key in themes.ACCENTS:
            u.configure(accent=key)
            for mode in ['dark', 'light']:
                d.switch(mode)
                self.assertEqual(d.get(d.INTERFACE,'accent-color'), 'slate' if key=='grey' else key)
                self.assertEqual(d.get(d.INTERFACE, 'gtk-theme'), themes.name(mode, key))
                self.assertEqual(d.get(d.INTERFACE, 'icon-theme'),
                                 d.ICONS + '-dark' if mode == 'dark' else d.ICONS)
        with self.assertRaises(ValueError):
            u.configure(accent='bad')
        with u.CONFIG.open('ab') as f:
            f.write(b'/* later */')
        d.update({d.SHELL:{u.EXT_KEYS[0]:d.get(d.SHELL, u.EXT_KEYS[0]) + ['new']}})
        u.rollback()
        self.assertFalse(u.state().exists())
        self.assertEqual(u.CONFIG.read_bytes(),existing+b'/* later */')
        self.assertEqual(d.get(d.SHELL,u.EXT_KEYS[0]), ['original', d.EXT, 'new'])
        del before[d.SHELL]
        self.assertEqual(before, d.snapshot(before))
        self.assertFalse((d.APPS/'aurora-settings.desktop').exists())

    def test_weather(self):
        self.assertEqual(weather.current('check'), {})
        city = dict(name='Beijing', latitude=39.9, longitude=116.4)
        d.save(weather.city_path(),city)
        data = dict(current=dict(temperature_2m=12.1,apparent_temperature=11.9,
                                 weather_code=0,is_day=0),
                    daily=dict(temperature_2m_max=[14],temperature_2m_min=[4]))
        with patch.object(weather, 'request', return_value=data) as request:
            first = weather.current('check')
            self.assertEqual(first['temps'], [12,12,14,4])
            self.assertEqual(first, weather.current('check'))
            self.assertEqual(request.call_count,1)
            with patch.object(weather.time, 'time', return_value=first['updated']+1801):
                weather.current('check')
                self.assertEqual(request.call_count,2)
        with patch.object(weather, 'request', side_effect=TimeoutError):
            cached = weather.current('refresh')
            self.assertTrue(cached['offline'])
            self.assertEqual(cached['temps'],first['temps'])
            d.save(weather.city_path(),dict(city,latitude=21))
            self.assertNotIn('temps',weather.current('refresh'))
        with patch.object(weather,'request',return_value=data):
            self.assertIn('temps',weather.current('refresh'))

    def test_incremental_preview(self):
        old = {key: val for key, val in u.DEFAULT.items() if key not in (*u.DOCK_OPTIONS, 'buttons')}
        with patch.object(u,'EXTENSIONS',(u.LOCK,u.WEATHER)), patch.object(u,'DEFAULT',old):
            u.install()
            u.gtk4(True, False, d.load(d.STATE/u.config()['backup']/'before.json')['gtk'])
        before = d.STATE/u.config()['backup']/'before.json'
        data = before.read_bytes()
        u.install()
        self.assertEqual(data,before.read_bytes())
        self.assertIn(u.PREVIEWS,d.get(d.SHELL,u.EXT_KEYS[0]))
        self.assertTrue(u.config()['buttons'])
        self.assertIn(u.BUTTONS_IMPORT, u.CONFIG.read_bytes())
        u.configure(preview_delay=100,peek_opacity=80)
        with self.assertRaises(ValueError):
            u.configure(peek_opacity=101)
        u.rollback()
        self.assertNotIn(u.PREVIEWS,d.get(d.SHELL,u.EXT_KEYS[0]))
        self.assertFalse((d.DATA/'gnome-shell/extensions'/u.PREVIEWS).exists())

    def test_unify_launchers_and_rollback(self):
        rec = d.active()
        legacy = {}
        for name, title, action in [
            ('aurora-toggle.desktop', 'Aurora · 一键切换外观', 'toggle'),
            ('aurora-wallpapers.desktop', 'Aurora · 选择壁纸', 'wallpapers'),
        ]:
            path = d.APPS / name
            data = d.file_data(d.app_entry(title, action, 'preferences-desktop-theme', title))
            d.write_file(path, data)
            legacy[str(path)] = data
        rec['files'].update(legacy)
        d.save(d.ACTIVE, rec)
        # Simulate pre-unification v2 install with old aurora-settings.desktop.
        old_main = d.file_data(d.app_entry('Aurora · 外观设置', 'settings',
                                           'preferences-desktop-theme', '旧入口'))
        with patch.object(u, 'settings_entry', return_value=old_main), \
             patch.object(u, 'unify_launchers', lambda *a, **kw: None):
            u.install()
        for path in legacy:
            self.assertTrue(Path(path).exists())
        # Incremental apply unifies launchers and reloads shell slot + white panel icon theme.
        u.install()
        for path in legacy:
            self.assertFalse(Path(path).exists())
        main = d.APPS / u.MAIN_APP
        self.assertTrue(main.is_file())
        text = main.read_text()
        self.assertIn('Name=Aurora\n', text)
        self.assertIn('Icon=preferences-desktop-wallpaper\n', text)
        self.assertIn('Actions=Toggle;Wallpapers;Dock;Weather;\n', text)
        self.assertEqual(d.get(d.USER_THEME, 'name'), 'Aurora2-Light-B')
        self.assertEqual(d.get(d.INTERFACE, 'icon-theme'), d.ICONS)
        self.assertTrue(u.status())
        # Idempotent re-apply keeps state unchanged.
        snap = u.config()
        u.install()
        self.assertEqual(snap, u.config())
        # Rollback restores the two v1 shortcuts and removes aurora-settings.desktop.
        u.rollback()
        self.assertFalse(main.exists())
        for path, data in legacy.items():
            self.assertEqual(d.read_file(Path(path)), data)


class GdmTest(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        for folder in ['admin','alternatives','var','themes']:
            (root/folder).mkdir()
        local = root/'themes/Yaru'
        shutil.copyfile(admin.YARU, local)
        m = patch.multiple(admin, ALT=[*admin.ALT,'--admindir',str(root/'admin'),
            '--altdir',str(root/'alternatives'),'--log',str(root/'log')],
            LINK=root/admin.NAME,YARU=local,DEST=root/'themes/Aurora',BACKUP=root/'var',
            STATE=root/'var/selection.json')
        m.start()
        self.addCleanup(m.stop)
        admin.alt('--install',admin.LINK,admin.NAME,local,'15')

    def test_gdm_isolated(self):
        data = gdm.BUNDLE.read_bytes()
        for mode in ('auto','manual'):
            if mode == 'manual':
                admin.alt('--set', admin.NAME, admin.YARU)
            before = admin.selection()
            admin.install(data,hashlib.sha256(data).hexdigest())
            self.assertTrue(gdm.active())
            admin.restore()
            self.assertEqual(admin.selection(),before)
            self.assertFalse(admin.DEST.exists())
        with self.assertRaises(RuntimeError), patch.object(admin,'verify',side_effect=RuntimeError):
            admin.install(data,hashlib.sha256(data).hexdigest())
        self.assertFalse(admin.STATE.exists())
        self.assertEqual(admin.selection(),before)
