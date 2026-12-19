"""Replay the current live installation (v1 + v2) under a temporary root and memory backend."""
import os
os.environ['GSETTINGS_BACKEND'] = 'memory'
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import desktop as d
import upgrade as u
import weather

record = d.active()
v1_source = d.STATE / record['backup']
v1_original = d.load(v1_source / 'before.json')
additional = v1_source / 'before-legacy.json'
legacy = d.load(additional) if additional.exists() else {}
has_v2 = u.state().is_file()
v2_prefs = u.config() if has_v2 else None
v2_source = (d.STATE / v2_prefs['backup']) if has_v2 else None

with TemporaryDirectory() as work:
    tmp = Path(work)
    real_home = Path.home()

    def rebase_path(raw):
        path = tmp / 'home' / Path(raw).relative_to(real_home)
        if '..' in path.parts or not path.is_relative_to(tmp):
            raise ValueError(raw)
        return str(path)

    def rebase_item(value):
        item = dict(value)
        if item.get('type') == 'link':
            item['target'] = str(tmp / 'links' / Path(item['target']).name)
        return item

    def rebase_map(items):
        return {rebase_path(k): rebase_item(v) for k, v in items.items()}

    def create(path, value):
        d.write_file(Path(path), value)

    d.STATE = tmp / 'state'
    d.ACTIVE = d.STATE / 'active.json'
    d.DATA = tmp / 'home/.local/share'
    d.APPS = d.DATA / 'applications'
    d.LEGACY_CURSOR = tmp / 'home/.icons' / d.CURSOR
    u.CONFIG = tmp / 'home/.config/gtk-4.0/gtk.css'
    weather.CACHE = tmp / 'home/.cache/aurora-desktop/weather.json'

    v1_folder = d.STATE / record['backup']
    rec_copy = dict(record, files=rebase_map(record['files']))
    orig_copy = dict(v1_original, files=rebase_map(v1_original['files']))
    legacy_copy = rebase_map(legacy)
    expected_v1 = {**orig_copy['files'], **legacy_copy}
    assert set(expected_v1) == set(rec_copy['files'])
    for name, item in rec_copy['files'].items():
        create(name, item)
    d.save(v1_folder / 'before.json', orig_copy)
    if legacy_copy:
        d.save(v1_folder / 'before-legacy.json', legacy_copy)
    d.save(d.ACTIVE, rec_copy)

    if has_v2:
        v2_folder = d.STATE / v2_prefs['backup']
        v2_folder.mkdir(parents=True, exist_ok=True)
        for json_file in v2_source.glob('*.json'):
            obj = d.load(json_file)
            if json_file.name == 'before.json':
                obj['files'] = rebase_map(obj['files'])
            elif json_file.name == 'previews.json':
                obj = rebase_map(obj)
            elif json_file.name == 'before-launchers.json':
                obj['shortcuts'] = rebase_map(obj['shortcuts'])
            elif json_file.name == 'before-ext-uuids.json':
                obj['files'] = rebase_map(obj['files'])
                obj['removed'] = [rebase_path(p) for p in obj['removed']]
            d.save(v2_folder / json_file.name, obj)
        d.save(u.state(), v2_prefs)
        v2_manifest = u.manifest(v2_folder)
        for name, item in v2_manifest['files'].items():
            create(name, item)
        for retired in u.retired_shortcuts():
            Path(retired).unlink(missing_ok=True)
        u.gtk4(v2_prefs['glassy'], v2_prefs.get('buttons', False), v2_manifest['gtk'])
        d.save(weather.city_path(), {'name': 'Drill', 'label': 'Drill', 'latitude': 0, 'longitude': 0})
        d.save(weather.CACHE, {'temps': [16, 15, 22, 10]})

    d.update(d.desired('dark', rec_copy['pair']))
    shell = orig_copy['settings'][d.SHELL]
    enabled = list(dict.fromkeys(shell['enabled-extensions']['value'] + [d.EXT] +
                                 (list(u.EXTENSIONS) if has_v2 else [])))
    d.update({d.SHELL: {'enabled-extensions': enabled,
                        'disabled-extensions': shell['disabled-extensions']['value']}})
    d.restore()
    assert not d.ACTIVE.exists()
    assert not u.state().exists()
    for name, item in expected_v1.items():
        assert d.read_file(Path(name)) == item, name
    if has_v2:
        for name in u.manifest(d.STATE / v2_prefs['backup'])['files']:
            assert not Path(name).exists(), name
        for ext in (*u.EXTENSIONS, *u.legacy_uuids()):
            assert not (d.DATA / 'gnome-shell/extensions' / ext).exists(), ext
        assert d.read_file(u.CONFIG) == v2_manifest['gtk']
        assert d.read_file(weather.city_path()) == v2_manifest['city']
        assert d.read_file(weather.CACHE) == v2_manifest['cache']
    restored = d.snapshot(orig_copy['settings'])
    for schema, fields in orig_copy['settings'].items():
        for key, item in fields.items():
            assert restored[schema][key]['user'] == item['user'], (schema, key)
    print('Restored full v1+v2 in isolation:', len(expected_v1), 'v1 entries,',
          len(v2_manifest['files']) if has_v2 else 0, 'v2 entries,',
          sum(len(s) for s in restored.values()), 'user settings.')
