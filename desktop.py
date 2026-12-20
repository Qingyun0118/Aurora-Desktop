"""GNOME settings and reversible, per-user deployment."""
import base64
from datetime import datetime
from functools import lru_cache
import json
import os
from pathlib import Path
import re
import stat
import subprocess
from tempfile import NamedTemporaryFile
import time

from gi.repository import Gio, GLib
from build import ASSETS, OUT, ICONS, CURSOR, ROOT
from gallery import DEFAULTS, SCENES, image_path, validate

HOME = Path.home()
DATA = Path(GLib.get_user_data_dir())
APPS = DATA / 'applications'
APP_ICON = ROOT / 'styles' / 'aurora.png'
LEGACY_CURSOR = HOME / '.icons' / CURSOR
STATE = Path(GLib.get_user_state_dir()) / 'aurora-desktop'
ACTIVE = STATE / 'active.json'
EXT = 'user-theme@gnome-shell-extensions.gcampax.github.com'
DOCK_EXT = 'ubuntu-dock@ubuntu.com'
INTERFACE = 'org.gnome.desktop.interface'
BACKGROUND = 'org.gnome.desktop.background'
SHELL = 'org.gnome.shell'
USER_THEME = SHELL + '.extensions.user-theme'
DOCK = SHELL + '.extensions.dash-to-dock'
KEYS = {'light': 'picture-uri', 'dark': 'picture-uri-dark'}
PINS = {
    'wechat.desktop': ('wechat', Path('/usr/share/applications/wechat.desktop')),
    'zotero.desktop': ('zotero', HOME / '.local/opt/Zotero/zotero.desktop'),
    'snap-store_snap-store.desktop': ('softwarecenter', Path('/var/lib/snapd/desktop/applications/snap-store_snap-store.desktop')),
}
DOCK_VALUES = {
    'dock-position': 'BOTTOM', 'dock-fixed': False, 'extend-height': False,
    'manualhide': False, 'intellihide': False, 'autohide': True,
    'require-pressure-to-show': True, 'autohide-in-fullscreen': False,
    'show-dock-urgent-notify': False, 'hotkeys-show-dock': False,
    'hide-delay': 0.2, 'animation-time': 0.2, 'dash-max-icon-size': 44,
    'force-straight-corner': False, 'apply-custom-theme': False,
    'custom-background-color': False, 'transparency-mode': 'DEFAULT',
}


def stamp():
    return datetime.now().strftime('%Y%m%d-%H%M%S-%f')


def atomic(path, value, mode=0o600):
    path.parent.mkdir(parents=True, exist_ok=True)
    with NamedTemporaryFile(dir=path.parent, delete=False) as f:
        f.write(value)
        os.fchmod(f.fileno(), mode)
        f.flush()
        os.fsync(f.fileno())
    os.replace(f.name, path)


def save(path, obj):
    atomic(path, (json.dumps(obj, ensure_ascii=False, indent=2) + '\n').encode())


def load(path):
    return json.loads(path.read_text())


def active():
    if not ACTIVE.is_file():
        raise RuntimeError('尚未应用 Aurora Desktop，请先运行 ./aurora apply')
    rec = load(ACTIVE)
    if rec['root'] != str(ROOT):
        raise RuntimeError('检测到其他位置的 Aurora 项目，请先从原位置恢复。')
    return rec


@lru_cache(maxsize=None)
def settings(schema):
    src = Gio.SettingsSchemaSource.get_default()
    if not src.lookup(schema, True):
        raise RuntimeError('缺少 GNOME 设置架构 ' + schema)
    return Gio.Settings.new(schema)


def get(schema, key):
    return settings(schema).get_value(key).unpack()


def update(values):
    batches = []
    for schema, fields in values.items():
        s = settings(schema)
        desc = s.props.settings_schema
        items = []
        for key, value in fields.items():
            if not desc.has_key(key):
                raise RuntimeError(f'{schema} 缺少 {key}')
            k = desc.get_key(key)
            v = GLib.Variant(k.get_value_type().dup_string(), value)
            if not k.range_check(v) or not s.is_writable(key):
                raise RuntimeError(f'{key} 不允许设置为 {value}')
            if s.get_value(key) != v:
                items.append((key, v))
        if items:
            batches.append((schema, s, items))
    for schema, _, items in batches:
        writer = Gio.Settings.new(schema)
        writer.delay()
        for key, v in items:
            if not writer.set_value(key, v):
                raise RuntimeError(f'无法设置 {key}')
        writer.apply()
    Gio.Settings.sync()
    for _, s, items in batches:
        for key, v in items:
            if s.get_value(key) != v:
                raise RuntimeError(f'写入后核对失败：{key}')


def snapshot(values):
    result = {}
    for schema, fields in values.items():
        obj = settings(schema)
        result[schema] = {}
        for key in fields:
            if not obj.props.settings_schema.has_key(key):
                raise RuntimeError(f'本机不支持 {schema} {key}')
            raw = obj.get_user_value(key)
            result[schema][key] = {'user': raw.unpack() if raw is not None else None,
                                   'value': get(schema, key)}
    return result


def restore_values(previous, managed=(EXT,)):
    for schema, fields in previous.items():
        s = settings(schema)
        for key, item in fields.items():
            if schema == SHELL:
                # Do not disable extensions the user installed after Aurora.
                current = get(schema, key)
                old = item['value']
                if [v for v in current if v not in managed] != [v for v in old if v not in managed]:
                    merged = [v for v in current if v not in managed]
                    for index, value in enumerate(old):
                        if value in managed:
                            merged.insert(index, value)
                    update({schema: {key: merged}})
                    continue
            if item['user'] is None:
                s.reset(key)
            else:
                # An explicit choice can be equal to the default. Preserve that
                # distinction even when the effective value already matches.
                value = GLib.Variant(s.get_value(key).get_type_string(), item['user'])
                if s.get_user_value(key) != value and not s.set_value(key, value):
                    raise RuntimeError(f'无法恢复 {schema} {key}')
    Gio.Settings.sync()


def mode():
    return 'dark' if get(INTERFACE, 'color-scheme') == 'prefer-dark' else 'light'


def theme_values(choice):
    if ACTIVE.with_name('v2.json').is_file():
        import upgrade
        return upgrade.theme(choice, upgrade.config())
    name = ICONS + '-' + choice.title()
    return {
        INTERFACE: {'gtk-theme': name, 'icon-theme': ICONS + '-' + choice,
                    'color-scheme': 'prefer-dark' if choice == 'dark' else 'default'},
        USER_THEME: {'name': name},
    }


def desired(choice, pair):
    values = theme_values(choice)
    values[INTERFACE].update({'cursor-theme': CURSOR, 'cursor-size': 24, 'enable-animations': True})
    values[BACKGROUND] = {**{KEYS[k]: uri for k, uri in pair.items()}, 'picture-options': 'zoom'}
    values[DOCK] = DOCK_VALUES
    return values


def switch(choice):
    active()
    values = theme_values(choice)
    before = snapshot(values)
    try:
        update(values)
    except Exception:
        restore_values(before)
        raise


def choose(path, choice=None):
    from gi.repository import GdkPixbuf
    rec = active()
    path = path.expanduser().resolve(strict=True)
    if not path.is_file() or not GdkPixbuf.Pixbuf.get_file_info(str(path))[0]:
        raise ValueError('无法读取图片，请使用本地 JPEG 或 PNG 图片。')
    choice = choice or mode()
    uri = path.as_uri()
    update({BACKGROUND: {KEYS[choice]: uri}})
    rec['pair'][choice] = uri
    save(ACTIVE, rec)


def restore_pair():
    rec = active()
    for uri in rec['pair'].values():
        if not Gio.File.new_for_uri(uri).query_exists(None):
            raise FileNotFoundError(uri)
    update({BACKGROUND: {KEYS[k]: uri for k, uri in rec['pair'].items()}})


def entry(text, icon):
    # Only replace the Desktop Entry icon. Desktop Action groups may have their own.
    match = re.search(r'(?ms)^\[Desktop Entry\]\r?\n(.*?)(?=^\[|\Z)', text)
    if not match or not re.search(r'(?m)^Exec=', match[1]):
        raise ValueError('启动器缺少 Desktop Entry 或 Exec')
    section, count = re.subn(r'(?m)^Icon=[^\r\n]*', 'Icon=' + icon, match[1])
    if count != 1:
        raise ValueError('无法唯一确定启动器的主图标')
    return text[:match.start(1)] + section + text[match.end(1):]


def app_entry(name, action, icon, comment):
    return ('[Desktop Entry]\nType=Application\n' + f'Name={name}\nComment={comment}\n'
            f'Exec="{ROOT / "aurora"}" {action}\nIcon={icon}\n'
            'Terminal=false\nCategories=Settings;DesktopSettings;\nStartupNotify=false\n'
            'Keywords=Aurora;WhiteSur;壁纸;主题;深色;浅色;\n').encode()


def file_data(content, perms=0o644):
    return {'type': 'file', 'bytes': base64.b64encode(content).decode(), 'mode': perms}


def read_file(path):
    if path.is_symlink():
        return {'type': 'link', 'target': os.readlink(path)}
    if not path.exists():
        return {'type': 'absent'}
    if not path.is_file():
        raise FileExistsError(f'保留已有目录：{path}')
    return file_data(path.read_bytes(), stat.S_IMODE(path.stat().st_mode))


def write_file(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    if data['type'] == 'absent':
        path.unlink(missing_ok=True)
    elif data['type'] == 'link':
        tmp = path.with_name('.aurora-' + stamp())
        tmp.symlink_to(data['target'])
        tmp.replace(path)
    else:
        atomic(path, base64.b64decode(data['bytes']), data['mode'])


def refresh_desktop_db():
    if os.environ.get('GSETTINGS_BACKEND') == 'memory':
        return
    try:
        subprocess.run(['update-desktop-database', str(APPS)],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=5)
    except (FileNotFoundError, subprocess.SubprocessError):
        pass


def launchers(refresh=False):
    items = {}
    for filename, (icon, source) in PINS.items():
        destination = APPS / filename
        if not refresh and destination.exists():
            source = destination
        elif not source.is_file():
            continue
        data = entry(source.read_bytes().decode(), icon)
        items[destination] = file_data(data.encode())
    return items


def deploy_files():
    result = {}
    links = {DATA / 'icons' / CURSOR: ASSETS / CURSOR}
    if LEGACY_CURSOR.parent.resolve() != (DATA / 'icons').resolve():
        links[LEGACY_CURSOR] = ASSETS / CURSOR
    for name in [ICONS, ICONS + '-light', ICONS + '-dark']:
        links[DATA / 'icons' / name] = OUT / 'icons' / name
    for choice in ('Light', 'Dark'):
        name = ICONS + '-' + choice
        links[DATA / 'themes' / name] = OUT / name
    for path, target in links.items():
        if path.exists() or path.is_symlink():
            if path.name == CURSOR and (path / 'cursors/left_ptr').is_file():
                continue
            raise FileExistsError(f'不会覆盖现有的主题或链接：{path}')
        result[path] = {'type': 'link', 'target': str(target)}
    result.update(launchers())
    result[APPS / 'aurora-toggle.desktop'] = file_data(app_entry(
        'Aurora · 一键切换外观', 'toggle', APP_ICON,
        '在浅色和深色之间切换，同时切换壁纸'))
    result[APPS / 'aurora-wallpapers.desktop'] = file_data(app_entry(
        'Aurora · 选择壁纸', 'wallpapers', APP_ICON,
        '为当前外观选图、恢复壁纸组合或还原桌面'))
    return result


def refresh_launchers():
    rec = active()
    fresh = {p: data for p, data in launchers(refresh=True).items() if str(p) in rec['files']}
    for path in fresh:
        if read_file(path) != rec['files'][str(path)]:
            raise RuntimeError(f'{path} 已由用户修改，停止覆盖。')
    backup = STATE / rec['backup'] / ('sync-' + stamp() + '.json')
    save(backup, rec['files'])
    for path, data in fresh.items():
        write_file(path, data)
        rec['files'][str(path)] = data
        save(ACTIVE, rec)
    refresh_desktop_db()


def extensions():
    # Shell may briefly be busy while User Themes reloads its stylesheet.
    for pause in (0, 0.35, 0.8):
        time.sleep(pause)
        proc = subprocess.run(['gnome-extensions', 'list', '--active'],
                              capture_output=True, text=True, timeout=10)
        if proc.returncode == 0 and proc.stdout.strip():
            return proc.stdout.splitlines()
    raise RuntimeError('无法读取当前 GNOME 扩展，请在已登录的桌面会话中运行。')


def validate_assets():
    for key in SCENES:
        validate(image_path(key))
    for choice in KEYS:
        directory = OUT / (ICONS + '-' + choice.title())
        for rel in ['gtk-3.0/gtk.css', 'gnome-shell/gnome-shell.css']:
            if not (directory / rel).is_file():
                raise FileNotFoundError(directory / rel)
        for icon, _ in PINS.values():
            if not (OUT / 'icons' / (ICONS + '-' + choice) / 'apps/scalable' / (icon + '.svg')).is_file():
                raise FileNotFoundError(icon)
    if (ASSETS / CURSOR / 'cursors/left_ptr').read_bytes()[:4] != b'Xcur':
        raise ValueError('光标文件无效')


def apply():
    if ACTIVE.is_file():
        rec = active()
        # Upgrade early installs that only registered the XDG cursor path.
        if (str(LEGACY_CURSOR) not in rec['files']
                and read_file(LEGACY_CURSOR)['type'] == 'absent'):
            dest = STATE / rec['backup'] / 'before-legacy.json'
            save(dest, {str(LEGACY_CURSOR): read_file(LEGACY_CURSOR)})
            LEGACY_CURSOR.parent.mkdir(exist_ok=True)
            rec['files'][str(LEGACY_CURSOR)] = {'type': 'link', 'target': str(ASSETS / CURSOR)}
            save(ACTIVE, rec)
            LEGACY_CURSOR.symlink_to(ASSETS / CURSOR)
            print('已添加 Xcursor 兼容链接。')
        print('已应用，不会覆盖首次备份。')
        return
    validate_assets()
    running = extensions()
    if DOCK_EXT not in running or get(SHELL, 'disable-user-extensions'):
        raise RuntimeError('请先检查当前用户会话和 Ubuntu Dock 状态。')
    choice = mode()
    pair = {k: image_path(v).as_uri() for k, v in DEFAULTS.items()}
    wanted = desired(choice, pair)
    snapshot_keys = {**wanted, SHELL: ['enabled-extensions', 'disabled-extensions']}
    targets = deploy_files()
    backup = {'settings': snapshot(snapshot_keys),
              'files': {str(k): read_file(k) for k in targets},
              'active_extensions': running, 'favorites': get(SHELL, 'favorite-apps')}
    rec = {'root': str(ROOT), 'backup': stamp(), 'pair': pair,
           'files': {str(k): v for k, v in targets.items()}}
    dest = STATE / rec['backup'] / 'before.json'
    save(dest, backup)
    print('已备份到', dest, flush=True)
    save(ACTIVE, rec)
    try:
        for path, data in targets.items():
            write_file(path, data)
        if EXT not in running:
            subprocess.run(['gnome-extensions', 'enable', EXT], check=True)
        for _ in range(25):
            if EXT in extensions():
                break
            time.sleep(0.2)
        else:
            raise RuntimeError('User Themes 启用失败')
        update(wanted)
        if not set(running).issubset(extensions()):
            raise RuntimeError('原有扩展状态发生变化。')
        if get(SHELL, 'favorite-apps') != backup['favorites']:
            raise RuntimeError('Dock 固定应用顺序发生变化。')
    except (Exception, KeyboardInterrupt):
        restore()
        raise
    print('已应用 Aurora Desktop。')


def restore():
    if ACTIVE.with_name('v2.json').is_file():
        import upgrade
        upgrade.rollback()
    rec = active()
    folder = STATE / rec['backup']
    before = load(folder / 'before.json')
    if (folder / 'before-legacy.json').exists():
        before['files'].update(load(folder / 'before-legacy.json'))
    now = {path: read_file(Path(path)) for path in rec['files']}
    save(folder / ('pre-restore-' + stamp() + '.json'),
         {'files': now, 'settings': snapshot(before['settings']), 'pair': rec['pair']})
    restore_values(before['settings'])
    for path, data in now.items():
        if data == rec['files'][path]:
            write_file(Path(path), before['files'][path])
        elif data != before['files'][path]:
            print('已保留后续修改的文件：', path)
    if (before['files'].get(str(LEGACY_CURSOR), {}).get('type') == 'absent'
            and LEGACY_CURSOR.parent.is_dir() and not any(LEGACY_CURSOR.parent.iterdir())):
        LEGACY_CURSOR.parent.rmdir()
    ACTIVE.unlink()
    refresh_desktop_db()
    print('已还原原有桌面，备份保留于', folder)


def status():
    running = extensions()
    print('已应用' if ACTIVE.is_file() else '未应用', '·', mode())
    print('User Themes', EXT in running, '· Ubuntu Dock', DOCK_EXT in running)
    if not ACTIVE.is_file():
        return True
    rec = active()
    before = load(STATE / rec['backup'] / 'before.json')
    errors = []
    for schema, fields in desired(mode(), rec['pair']).items():
        for key, target in fields.items():
            if get(schema, key) != target:
                errors.append(f'{key} 当前为 {get(schema, key)!r}，预期 {target!r}')
    import upgrade
    retired = upgrade.retired_shortcuts()
    for path, target in rec['files'].items():
        if path in retired and read_file(Path(path))['type'] == 'absent':
            continue
        if read_file(Path(path)) != target or not Path(path).exists():
            errors.append('文件已变化：' + path)
    if not {EXT, DOCK_EXT}.issubset(running):
        errors.append('必要扩展未运行')
    if not set(before['active_extensions']).issubset(running):
        errors.append('先前的部分扩展不再运行')
    print('主题', get(USER_THEME, 'name'), '· 图标', get(INTERFACE, 'icon-theme'))
    print('备份', STATE / rec['backup'])
    print('\n'.join(errors) if errors else '桌面配置与已安装文件核对通过。')
    return not errors
