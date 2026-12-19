"""Never connect to the user's settings backend or deploy to their home."""
import os
os.environ['GSETTINGS_BACKEND'] = 'memory'
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import desktop as d


class DesktopTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = root = Path(folder.name)
        self.apps = root / 'data/applications'
        self.apps.mkdir(parents=True)
        self.state = root / 'state'
        self.source = root / 'Zotero/zotero.desktop'
        self.source.parent.mkdir()
        self.text = '[Desktop Entry]\nExec=example %U\nIcon=/original\n[Desktop Action Search]\nIcon=search\n'
        self.source.write_text(self.text)
        self.link = self.apps / 'zotero.desktop'
        self.link.symlink_to(self.source)
        self.pins = {name:(code,self.source) for name,(code,_) in d.PINS.items()}
        overrides = patch.multiple(d, APPS=self.apps, DATA=root/'data', STATE=self.state,
                                   LEGACY_CURSOR=root/'.icons'/d.CURSOR,
                                   ACTIVE=self.state/'active.json', PINS=self.pins,
                                   extensions=lambda:[d.DOCK_EXT,d.EXT], validate_assets=lambda:None)
        overrides.start()
        self.addCleanup(overrides.stop)
        d.update({d.INTERFACE:{'gtk-theme':'Yaru-blue', 'color-scheme':'default'},
                  d.DOCK:{'intellihide':True, 'hotkeys-show-dock':True},
                  d.SHELL:{'enabled-extensions':['my-extension']}})
        self.assertFalse(d.ACTIVE.exists())

    def tearDown(self):
        if d.ACTIVE.is_file():
            d.restore()

    def test_lifecycle(self):
        previous = d.snapshot({**d.desired('light',dict.fromkeys(d.KEYS,'')),
                               d.SHELL:['enabled-extensions','disabled-extensions']})
        d.apply()
        baseline = d.active()
        self.assertEqual(d.LEGACY_CURSOR.resolve(), d.ASSETS / d.CURSOR)
        d.apply()
        self.assertEqual(baseline,d.active())
        self.assertFalse(self.link.is_symlink())
        self.assertEqual(self.source.read_text(),self.text)
        self.assertEqual(self.link.read_text(),self.text.replace('Icon=/original','Icon=zotero'))
        self.assertFalse(d.get(d.DOCK,'intellihide'))
        self.assertTrue(d.get(d.DOCK,'autohide'))
        self.assertFalse(d.get(d.DOCK,'autohide-in-fullscreen'))
        self.assertFalse(d.get(d.DOCK,'hotkeys-show-dock'))
        self.assertFalse(d.get(d.DOCK,'show-dock-urgent-notify'))
        d.switch('dark')
        self.assertEqual(d.get(d.USER_THEME,'name'),'Aurora-WhiteSur-Dark')
        self.assertIn('dark',d.get(d.INTERFACE,'icon-theme'))
        d.switch('light')
        d.refresh_launchers()
        self.assertTrue(d.status())
        d.restore()
        self.assertEqual(previous,d.snapshot(previous))
        self.assertTrue(self.link.is_symlink())
        self.assertFalse(d.LEGACY_CURSOR.is_symlink())
        self.assertEqual(self.link.resolve(), self.source)
        self.assertEqual(list(self.apps.iterdir()),[self.link])

    def test_pair(self):
        d.apply()
        original = d.active()['pair']
        d.switch('light')
        photo = d.image_path('totoro041')
        d.choose(photo)
        self.assertEqual(d.get(d.BACKGROUND,'picture-uri'),photo.as_uri())
        self.assertEqual(d.get(d.BACKGROUND,'picture-uri-dark'),original['dark'])
        d.switch('dark')
        d.choose(d.image_path('totoro029'))
        self.assertEqual(d.get(d.BACKGROUND,'picture-uri'),photo.as_uri())
        saved = d.active()['pair']
        d.update({d.BACKGROUND:{k:'' for k in d.KEYS.values()}})
        d.switch('light')
        self.assertEqual(d.get(d.BACKGROUND, 'picture-uri'),'')
        d.restore_pair()
        for key, uri in saved.items():
            self.assertEqual(d.get(d.BACKGROUND,d.KEYS[key]),uri)

    def test_external_changes(self):
        d.apply()
        self.link.write_text('local user edits')
        d.update({d.SHELL:{'enabled-extensions':['my-extension', d.EXT, 'new']}})
        with self.assertRaises(RuntimeError):
            d.refresh_launchers()
        d.restore()
        self.assertEqual(self.link.read_text(),'local user edits')
        self.assertEqual(d.get(d.SHELL,'enabled-extensions'),['my-extension','new'])

    def test_rollback(self):
        original = d.write_file
        def broken(path,data):
            if path == self.apps/'aurora-toggle.desktop' and data['type']=='file':
                raise RuntimeError('simulated write failure')
            original(path,data)
        with patch.object(d,'write_file', broken), self.assertRaises(RuntimeError):
            d.apply()
        self.assertFalse(d.ACTIVE.exists())
        self.assertTrue(self.link.is_symlink())
        self.assertEqual(self.source.read_text(),self.text)
        self.assertEqual(list(self.apps.iterdir()),[self.link])

    def test_no_replace(self):
        loc = d.DATA/'icons'/d.ICONS
        loc.mkdir(parents=True)
        with self.assertRaises(FileExistsError):
            d.apply()
        self.assertTrue(loc.is_dir())
        self.assertFalse(d.ACTIVE.exists())

    def test_missing_optional_pins(self):
        missing = {name: (code, self.root / 'nonexistent' / name) for name, (code, _) in d.PINS.items()}
        self.link.unlink()
        with patch.object(d, 'PINS', missing):
            d.apply()
            self.assertTrue(d.status())
            d.refresh_launchers()
            for name in missing:
                self.assertFalse((self.apps / name).exists())
            d.restore()
            self.assertEqual(list(self.apps.iterdir()), [])


if __name__ == '__main__':
    unittest.main()
