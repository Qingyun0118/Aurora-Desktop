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
        self.assertIn(f'Icon={d.APP_ICON}\n', text)
        self.assertTrue(d.APP_ICON.is_file())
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

    def test_update_existing_launcher_icon(self):
        old = u.settings_entry('preferences-desktop-wallpaper')
        with patch.object(u, 'settings_entry', return_value=old):
            u.install()
        main = d.APPS / u.MAIN_APP
        edited = d.file_data(b'[Desktop Entry]\nName=Custom\n')
        d.write_file(main, edited)
        u.install()
        self.assertEqual(d.read_file(main), edited)
        d.write_file(main, old)
        u.install()
        self.assertEqual(d.read_file(main), u.settings_entry())
        self.assertTrue(u.status())
        u.rollback()
        self.assertFalse(main.exists())

    def test_migrate_legacy_extension_uuids(self):
        u.install()
        prefs = u.config()
        folder = d.STATE / prefs['backup']
        before = d.load(folder / 'before.json')
        legacy_uuids = tuple(f'{p}legacy.local' for p in u.EXT_PREFIXES)
        # Rewrite installed extensions into an older @legacy.local layout to simulate an older install.
        new_files = dict(before['files'])
        for old_uuid, new_uuid in zip(legacy_uuids, u.EXTENSIONS):
            old_dir = d.DATA / 'gnome-shell/extensions' / old_uuid
            new_dir = d.DATA / 'gnome-shell/extensions' / new_uuid
            old_dir.mkdir(parents=True, exist_ok=True)
            for file in list(new_dir.iterdir()):
                old_file = old_dir / file.name
                item = new_files.pop(str(file))
                d.write_file(old_file, item)
                new_files[str(old_file)] = item
                file.unlink()
            new_dir.rmdir()
        before['files'] = new_files
        d.save(folder / 'before.json', before)
        d.update({d.SHELL: {u.EXT_KEYS[0]: ['original', d.EXT, *legacy_uuids], u.EXT_KEYS[1]: []}})
        # Running install() migrates cleanly to @aurora-desktop.local.
        u.install()
        enabled = d.get(d.SHELL, u.EXT_KEYS[0])
        for old_uuid in legacy_uuids:
            self.assertNotIn(old_uuid, enabled)
            self.assertFalse((d.DATA / 'gnome-shell/extensions' / old_uuid).exists())
        for new_uuid in u.EXTENSIONS:
            self.assertIn(new_uuid, enabled)
            self.assertTrue((d.DATA / 'gnome-shell/extensions' / new_uuid / 'metadata.json').is_file())
        self.assertTrue(u.status())
        u.rollback()
        for ext in (*u.EXTENSIONS, *legacy_uuids):
            self.assertNotIn(ext, d.get(d.SHELL, u.EXT_KEYS[0]))
            self.assertFalse((d.DATA / 'gnome-shell/extensions' / ext).exists())

    def test_full_fresh_ubuntu_apply_mutate_and_restore(self):
        # Start from a completely clean stock Ubuntu state (no active.json, no WeChat/Zotero).
        d.ACTIVE.unlink()
        missing_pins = {name: (code, self.root / 'absent' / name) for name, (code, _) in d.PINS.items()}
        user_gtk = b'/* user custom gtk4 rule */\n'
        d.atomic(u.CONFIG, user_gtk)
        stock_keys = {
            d.INTERFACE: ['gtk-theme', 'icon-theme', 'cursor-theme', 'cursor-size',
                          'color-scheme', 'accent-color', 'enable-animations',
                          'clock-show-date', 'clock-show-weekday', 'clock-format', 'clock-show-seconds'],
            d.BACKGROUND: ['picture-uri', 'picture-uri-dark', 'picture-options'],
            d.DOCK: list(d.DOCK_VALUES),
            d.USER_THEME: ['name'],
            u.WM: ['button-layout'],
            d.SHELL: u.EXT_KEYS,
        }
        d.update({
            d.INTERFACE: {'gtk-theme': 'Yaru-blue', 'icon-theme': 'Yaru-blue',
                          'cursor-theme': 'Yaru', 'cursor-size': 24, 'color-scheme': 'default',
                          'accent-color': 'blue', 'clock-show-date': False, 'clock-show-seconds': True},
            d.BACKGROUND: {'picture-uri': 'file:///usr/share/backgrounds/warty-final-ubuntu.png',
                           'picture-uri-dark': 'file:///usr/share/backgrounds/warty-final-ubuntu.png',
                           'picture-options': 'zoom'},
            d.DOCK: {'dock-position': 'LEFT', 'dock-fixed': True, 'intellihide': True,
                     'autohide': False, 'extend-height': True},
            d.USER_THEME: {'name': ''},
            u.WM: {'button-layout': ':minimize,maximize,close'},
            d.SHELL: {u.EXT_KEYS[0]: ['ubuntu-dock@ubuntu.com', 'my-user-ext@example'],
                      u.EXT_KEYS[1]: [d.EXT]},
        })
        stock = d.snapshot(stock_keys)
        with patch.object(d, 'PINS', missing_pins), \
             patch.object(d, 'LEGACY_CURSOR', self.root / '.icons' / d.CURSOR), \
             patch.object(d, 'validate_assets', lambda: None), \
             patch.object(d, 'extensions', lambda: [d.DOCK_EXT, d.EXT]):
            d.apply()
            u.install()
            # Exercise every user-facing mutation.
            d.switch('dark')
            u.configure(accent='purple', light=12, dark=45, logo=False,
                        preview_delay=180, peek_opacity=25, glassy=False, buttons=False, lock=False)
            u.configure(glassy=True, buttons=True, lock=True)
            d.choose(d.image_path('totoro029'))
            d.save(weather.city_path(), {'name': 'Demo', 'label': 'Demo', 'latitude': 1, 'longitude': 2})
            d.save(weather.CACHE, {'temps': [20, 19, 24, 15]})
            with u.CONFIG.open('ab') as fh:
                fh.write(b'/* added later by user */\n')
            d.update({d.SHELL: {u.EXT_KEYS[0]: d.get(d.SHELL, u.EXT_KEYS[0]) + ['later-ext@user']}})
            # Full restore back to stock Ubuntu.
            d.restore()
            self.assertFalse(d.ACTIVE.exists())
            self.assertFalse(u.state().exists())
            self.assertEqual(u.CONFIG.read_bytes(), user_gtk + b'/* added later by user */\n')
            self.assertFalse(weather.city_path().exists())
            self.assertFalse(weather.CACHE.exists())
            self.assertFalse((d.APPS / u.MAIN_APP).exists())
            for legacy in u.LEGACY_APPS:
                self.assertFalse((d.APPS / legacy).exists())
            for ext in u.EXTENSIONS:
                self.assertFalse((d.DATA / 'gnome-shell/extensions' / ext).exists())
            self.assertFalse((self.root / '.icons').exists())
            # User extension added after Aurora must remain enabled; Aurora extensions must be gone.
            self.assertEqual(d.get(d.SHELL, u.EXT_KEYS[0]),
                             ['ubuntu-dock@ubuntu.com', 'my-user-ext@example', 'later-ext@user'])
            del stock[d.SHELL]
            self.assertEqual(d.snapshot(stock), stock)
            # Re-applying after restore must also succeed cleanly.
            d.apply()
            u.install()
            self.assertTrue(u.status())
            d.restore()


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
