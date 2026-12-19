"""Replay the current installation record under a temporary root and a memory backend."""
import os
os.environ['GSETTINGS_BACKEND'] = 'memory'
from pathlib import Path
from tempfile import TemporaryDirectory
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import desktop as d

record = d.active()
source = d.STATE / record['backup']
original = d.load(source / 'before.json')
additional = source / 'before-legacy.json'
legacy = d.load(additional) if additional.exists() else {}
with TemporaryDirectory() as work:
    tmp = Path(work)
    d.STATE = tmp / 'state'
    d.ACTIVE = d.STATE / 'active.json'
    folder = d.STATE / record['backup']
    def rebase(items):
        local = {}
        for name, value in items.items():
            path = tmp / 'data' / Path(name).relative_to(Path.home())
            if '..' in path.parts or not path.is_relative_to(tmp):
                raise ValueError(name)
            local[str(path)] = value
        return local
    def create(path, value):
        # Point simulated links at test files. Never follow a live user link.
        if value['type'] == 'link':
            value['target'] = str(tmp / 'links' / Path(value['target']).name)
        d.write_file(path, value)
    record['files'] = rebase(record['files'])
    original['files'] = rebase(original['files'])
    legacy = rebase(legacy)
    expected = {**original['files'], **legacy}
    assert set(expected) == set(record['files'])
    for name, item in record['files'].items():
        create(Path(name), item)
    d.save(folder / 'before.json', original)
    if legacy:
        d.save(folder / 'before-legacy.json', legacy)
    d.save(d.ACTIVE,record)
    # Keep original per-user values distinguishable from GNOME defaults.
    d.update(d.desired('dark',record['pair']))
    shell = original['settings'][d.SHELL]
    enabled = shell['enabled-extensions']['value'].copy()
    if d.EXT not in enabled:
        enabled.append(d.EXT)
    d.update({d.SHELL:{'enabled-extensions':enabled,
                       'disabled-extensions':shell['disabled-extensions']['value']}})
    d.restore()
    assert not d.ACTIVE.exists()
    for name, item in expected.items():
        assert d.read_file(Path(name)) == item, name
    restored = d.snapshot(original['settings'])
    for schema, fields in original['settings'].items():
        for key, item in fields.items():
            assert restored[schema][key]['user'] == item['user'], (schema,key)
    print('Restored in isolation:',len(expected),'file/link states,',
          sum(len(s) for s in restored.values()),'user settings.')
