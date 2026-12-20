"""Reversible v1 -> v2 upgrade. GDM has a separate administrator lifecycle."""
from pathlib import Path
import json
import os
import stat
import time
from gi.repository import GLib
import desktop as d
import themes
import weather

WM = 'org.gnome.desktop.wm.preferences'
LOCK = 'aurora-lock@aurora-desktop.local'
WEATHER = 'aurora-weather@aurora-desktop.local'
PREVIEWS = 'aurora-previews@aurora-desktop.local'
EXTENSIONS = (LOCK, WEATHER, PREVIEWS)
EXT_PREFIXES = ('aurora-lock@', 'aurora-weather@', 'aurora-previews@')


def is_legacy_uuid(uuid):
    return uuid not in EXTENSIONS and uuid.startswith(EXT_PREFIXES)


def legacy_uuids(folder=None):
    found = set()
    for key in EXT_KEYS:
        found.update(x for x in d.get(d.SHELL, key) if is_legacy_uuid(x))
    ext_root = d.DATA / 'gnome-shell/extensions'
    if ext_root.is_dir():
        found.update(p.name for p in ext_root.iterdir() if is_legacy_uuid(p.name))
    if folder and (folder / 'before.json').is_file():
        for path in manifest(folder)['files']:
            parts = Path(path).parts
            if 'extensions' in parts:
                idx = parts.index('extensions')
                if idx + 1 < len(parts) and is_legacy_uuid(parts[idx + 1]):
                    found.add(parts[idx + 1])
    return tuple(sorted(found))
DOCK_OPTIONS = dict(previews=True, preview_delay=250, preview_animation=150,
                    peek=True, peek_delay=400, peek_opacity=15)
LIMITS = dict(preview_delay=2000, preview_animation=500, peek_delay=2000, peek_opacity=100)
CONFIG = Path(GLib.get_user_config_dir()) / 'gtk-4.0/gtk.css'
IMPORT = f'@import url("{(themes.STYLES / "glassy.css").as_uri()}"); /* Aurora Glassy */\n'.encode()
BUTTONS_IMPORT = f'@import url("{(themes.STYLES / "buttons.css").as_uri()}"); /* Aurora Buttons */\n'.encode()
DEFAULT = dict(light=20, dark=30, logo=True, accent='blue', slot='A', glassy=True, buttons=True,
               lock=True, **DOCK_OPTIONS)
EXT_KEYS = ['enabled-extensions', 'disabled-extensions']
LEGACY_APPS = ('aurora-toggle.desktop', 'aurora-wallpapers.desktop')
MAIN_APP = 'aurora-settings.desktop'


def settings_entry(icon=d.APP_ICON):
    entry = d.app_entry('Aurora', 'settings', icon,
                        '外观设置 · 壁纸、深浅色、状态栏、天气、Dock、文件管理器和锁屏').decode()
    entry += ('GenericName=外观设置\nStartupWMClass=local.aurora.Wallpapers\n'
              'Actions=Toggle;Wallpapers;Dock;Weather;\n')
    for action, title, command in [
        ('Toggle', '切换深浅色', 'toggle'), ('Wallpapers', '选择壁纸', 'wallpapers'),
        ('Dock', 'Dock 与窗口预览', 'dock'), ('Weather', '状态栏与天气', 'weather'),
    ]:
        entry += f'\n[Desktop Action {action}]\nName={title}\nExec="{d.ROOT / "aurora"}" {command}\n'
    return d.file_data(entry.encode())


def unify_launchers(reload_panel=False):
    """Retire the two v1 shortcuts only when they still match the install record."""
    prefs = config()
    folder = d.STATE / prefs['backup']
    backup = folder / 'before-launchers.json'
    main = d.APPS / MAIN_APP
    if backup.exists():
        # An existing unified launcher is managed only while it still matches
        # the recorded install. Keep the original rollback data intact.
        record = d.load(backup)
        installed = record['installed']
        if installed != settings_entry('preferences-desktop-wallpaper') or d.read_file(main) != installed:
            return
        target = settings_entry()
        d.write_file(main, target)
        try:
            d.save(backup, {**record, 'installed': target})
        except (Exception, KeyboardInterrupt):
            d.write_file(main, installed)
            raise
        d.refresh_desktop_db()
        return
    current = d.read_file(main)
    if current != d.load(folder / 'before.json')['files'][str(main)]:
        raise RuntimeError(f'保留已修改的启动器 {main}')
    previous = d.active()['files']
    retiring = {}
    for name in LEGACY_APPS:
        path = d.APPS / name
        data = d.read_file(path)
        if data['type'] == 'absent':
            continue
        if data != previous.get(str(path)):
            raise RuntimeError(f'保留已修改的启动器 {path}')
        retiring[str(path)] = data
    target = settings_entry()
    d.save(backup, dict(previous=current, shortcuts=retiring, installed=target, prefs=prefs))
    try:
        if current != target:
            d.write_file(main, target)
        for path in retiring:
            Path(path).unlink()
        d.refresh_desktop_db()
        if reload_panel:
            # User Themes reads CSS on a theme-name change. Keep both user tints.
            configure(logo=prefs['logo'])
    except (Exception, KeyboardInterrupt):
        for path, data in retiring.items():
            if d.read_file(Path(path))['type'] == 'absent':
                d.write_file(Path(path), data)
        d.write_file(main, current)
        backup.unlink()
        raise
    print('已整合为一个 Aurora 入口，可右键选择壁纸或切换深浅色。')


def retired_shortcuts():
    if not state().is_file():
        return {}
    path = d.STATE / config()['backup'] / 'before-launchers.json'
    return d.load(path)['shortcuts'] if path.is_file() else {}


def state():
    return d.ACTIVE.with_name('v2.json')


def config():
    d.active()
    if not state().is_file():
        raise RuntimeError('请先运行 ./aurora apply 升级到 Aurora 2.0')
    return d.load(state())


def theme(mode, prefs):
    accent = prefs['accent']
    return {d.USER_THEME: {'name': themes.name(mode, prefs['slot'])},
            d.INTERFACE: {'gtk-theme': themes.name(mode, accent),
                          'icon-theme': d.ICONS + '-dark' if mode == 'dark' else d.ICONS,
                          'accent-color': 'slate' if accent == 'grey' else accent,
                          'color-scheme': 'prefer-dark' if mode == 'dark' else 'default'}}


def extensions(enabled, ids):
    result = {}
    for key in EXT_KEYS:
        items = d.get(d.SHELL, key)
        if (key == EXT_KEYS[0]) == enabled:
            result[key] = list(dict.fromkeys(items + list(ids)))
        else:
            result[key] = [x for x in items if x not in ids]
    return result


def extension_files(ids):
    targets = {}
    for source in (d.ROOT / 'extensions').iterdir():
        if not source.is_dir():
            continue
        uuid = d.load(source / 'metadata.json')['uuid']
        if uuid not in ids:
            continue
        if uuid not in EXTENSIONS:
            raise ValueError(uuid)
        directory = d.DATA / 'gnome-shell/extensions' / uuid
        if directory.exists() or directory.is_symlink():
            raise FileExistsError(f'保留已有扩展目录 {directory}')
        for file in source.iterdir():
            text = file.read_text().replace('@PROJECT@', json.dumps(str(d.ROOT)))
            targets[directory / file.name] = d.file_data(text.encode())
    return targets


def files(prefs):
    targets = extension_files(EXTENSIONS)
    for folder in themes.build(prefs):
        targets[d.DATA / 'themes' / folder.name] = dict(type='link', target=str(folder))
    targets[d.APPS / MAIN_APP] = settings_entry()
    for path in targets:
        if d.read_file(path)['type'] != 'absent':
            raise FileExistsError(f'保留已有文件 {path}')
    return {str(k): v for k, v in targets.items()}


def gtk4(glassy, buttons, original):
    if CONFIG.is_symlink():
        raise ValueError(f'保留已有的 GTK 配置链接 {CONFIG}')
    data = CONFIG.read_bytes() if CONFIG.exists() else b''
    updated = data.replace(IMPORT, b'').replace(BUTTONS_IMPORT, b'')
    prefix = (IMPORT if glassy else b'') + (BUTTONS_IMPORT if buttons else b'')
    updated = prefix + updated
    if data == updated:
        return
    if not updated and original['type'] == 'absent':
        CONFIG.unlink(missing_ok=True)
    else:
        mode = stat.S_IMODE(CONFIG.stat().st_mode) if CONFIG.exists() else original.get('mode', 0o600)
        d.atomic(CONFIG, updated, mode)


def glass(enabled, original):
    buttons = state().is_file() and config().get('buttons', False)
    gtk4(enabled, buttons, original)


def enable_buttons(prefs):
    gtk = d.load(d.STATE / prefs['backup'] / 'before.json')['gtk']
    updated = {**prefs, 'buttons': True}
    gtk4(updated['glassy'], True, gtk)
    d.save(state(), updated)
    print('已启用全局 GTK 4 窗口控制按钮样式。')


def add_previews(prefs):
    # Incremental upgrade: retain the original v1 snapshot, track new files separately.
    folder = d.STATE / prefs['backup']
    additions = extension_files([PREVIEWS])
    if not additions:
        raise RuntimeError('缺少预览扩展')
    original = d.snapshot({d.SHELL: EXT_KEYS})
    d.save(folder / 'before-previews.json', dict(settings=original, prefs=prefs))
    d.save(folder / 'previews.json', {str(k): v for k, v in additions.items()})
    try:
        for path, item in additions.items():
            d.write_file(path, item)
        d.save(state(), {**DOCK_OPTIONS, **prefs})
        d.update({d.SHELL: extensions(True, [PREVIEWS])})
    except (Exception, KeyboardInterrupt):
        d.restore_values(original, [PREVIEWS])
        d.save(state(), prefs)
        for path, item in additions.items():
            if d.read_file(path) == item:
                path.unlink()
        directory = next(iter(additions)).parent
        if directory.exists() and not any(directory.iterdir()):
            directory.rmdir()
        (folder / 'previews.json').unlink()
        raise
    print('已将窗口预览加入 Aurora 2.0')


def wait_extensions_disabled(uuids):
    """Wait for GNOME Shell to unload extension stylesheets before deleting files."""
    if os.environ.get('GSETTINGS_BACKEND') == 'memory':
        return
    target = set(uuids)
    for _ in range(25):
        try:
            running = set(d.extensions())
        except Exception:
            return
        if not (running & target):
            time.sleep(0.25)
            return
        time.sleep(0.15)


def migrate_extensions():
    """Migrate older Aurora extension UUIDs to @aurora-desktop.local safely."""
    prefs = config()
    folder = d.STATE / prefs['backup']
    record_path = folder / 'before-ext-uuids.json'
    if record_path.exists():
        return
    old_uuids = legacy_uuids(folder)
    if not old_uuids:
        return
    current_manifest = manifest(folder)['files']
    legacy_paths = {p: item for p, item in current_manifest.items()
                    if any(f'/gnome-shell/extensions/{old}/' in p for old in old_uuids)}
    shell_lists = {k: d.get(d.SHELL, k) for k in EXT_KEYS}
    new_files = extension_files(EXTENSIONS)
    serialized = {str(k): v for k, v in new_files.items()}
    desired_on = [WEATHER, PREVIEWS] + ([LOCK] if prefs['lock'] else [])
    enabled = [x for x in shell_lists[EXT_KEYS[0]] if x not in old_uuids]
    enabled = list(dict.fromkeys(enabled + desired_on))
    disabled = [x for x in shell_lists[EXT_KEYS[1]]
                if x not in old_uuids and x not in desired_on]
    if not prefs['lock']:
        enabled = [x for x in enabled if x != LOCK]
    original_shell = d.snapshot({d.SHELL: EXT_KEYS})
    d.save(record_path, dict(files=serialized, removed=list(legacy_paths), settings=original_shell))
    try:
        for path, item in new_files.items():
            d.write_file(path, item)
        d.update({d.SHELL: {EXT_KEYS[0]: enabled, EXT_KEYS[1]: disabled}})
        wait_extensions_disabled(old_uuids)
        for path, item in legacy_paths.items():
            file = Path(path)
            if d.read_file(file) == item:
                file.unlink()
        for old in old_uuids:
            directory = d.DATA / 'gnome-shell/extensions' / old
            if directory.is_dir() and not any(directory.iterdir()):
                directory.rmdir()
    except (Exception, KeyboardInterrupt):
        d.restore_values(original_shell, (*EXTENSIONS, *old_uuids))
        for path, item in legacy_paths.items():
            if d.read_file(Path(path))['type'] == 'absent':
                d.write_file(Path(path), item)
        for path, item in new_files.items():
            if d.read_file(path) == item:
                path.unlink()
        for ext in EXTENSIONS:
            directory = d.DATA / 'gnome-shell/extensions' / ext
            if directory.is_dir() and not any(directory.iterdir()):
                directory.rmdir()
        record_path.unlink(missing_ok=True)
        raise
    print('已迁移扩展标识至 @aurora-desktop.local（下次重新登录后加载新标识）。')


def manifest(folder):
    before = d.load(folder / 'before.json')
    if (folder / 'before-launchers.json').exists():
        before['files'][str(d.APPS / MAIN_APP)] = d.load(folder / 'before-launchers.json')['installed']
    if (folder / 'previews.json').exists():
        before['files'].update(d.load(folder / 'previews.json'))
    if (folder / 'before-ext-uuids.json').exists():
        migrated = d.load(folder / 'before-ext-uuids.json')
        for old_path in migrated['removed']:
            before['files'].pop(old_path, None)
        before['files'].update(migrated['files'])
    return before


def install():
    record = d.active()
    if state().exists():
        if 'previews' not in config():
            add_previews(config())
        if 'buttons' not in config():
            enable_buttons(config())
        migrate_extensions()
        unify_launchers(reload_panel=True)
        print('Aurora 2.0 已安装，保留当前偏好。')
        return
    if d.EXT not in d.extensions() or d.get(d.SHELL, 'disable-user-extensions'):
        raise RuntimeError('请先启用 GNOME User Themes 扩展')
    prefs = dict(DEFAULT, backup='v2-' + d.stamp())
    items = files(prefs)
    existing = CONFIG.read_bytes() if CONFIG.exists() and not CONFIG.is_symlink() else b''
    if CONFIG.is_symlink() or IMPORT in existing or BUTTONS_IMPORT in existing:
        raise RuntimeError('GTK 配置为链接或含有既有 Aurora 导入，未做更改。')
    wanted = theme(d.mode(), prefs)
    wanted[d.INTERFACE].update({'clock-show-date': True, 'clock-show-weekday': True,
                                'clock-format': '24h', 'clock-show-seconds': False})
    wanted[WM] = {'button-layout': ':minimize,maximize,close'}
    wanted[d.SHELL] = extensions(True, EXTENSIONS)
    snapshot = d.snapshot({**wanted, d.BACKGROUND: list(d.KEYS.values())})
    dest = d.STATE / prefs['backup'] / 'before.json'
    before = dict(settings=snapshot, pair=record['pair'], gtk=d.read_file(CONFIG),
                  files=items, city=d.read_file(weather.city_path()), cache=d.read_file(weather.CACHE))
    d.save(dest, before)
    d.save(state(), prefs)
    try:
        for path, item in items.items():
            d.write_file(Path(path), item)
        gtk4(True, True, before['gtk'])
        d.update(wanted)
        unify_launchers()
    except (Exception, KeyboardInterrupt):
        rollback()
        raise
    print('已应用 Aurora 2.0，升级备份位于', dest)


def configure(**changes):
    old = {'buttons': False, **config()}
    prefs = {**old, **changes}
    if (prefs['accent'] not in themes.ACCENTS or not changes.keys() <= (DEFAULT.keys() - {'slot'})
            or not all(isinstance(prefs[k], bool) for k in ('peek', 'previews', 'lock', 'logo', 'glassy', 'buttons'))
            or not all(type(prefs[k]) is int and 0 <= prefs[k] <= limit for k, limit in LIMITS.items())
            or not all(0 <= prefs[k] <= 100 for k in themes.MODES)):
        raise ValueError('无效的外观参数')
    values = {}
    if changes.keys() & {'light', 'dark', 'logo'}:
        prefs['slot'] = 'B' if old['slot'] == 'A' else 'A'
        themes.shell(prefs, prefs['slot'])
    if changes.keys() & {'accent', 'light', 'dark', 'logo'}:
        values = theme(d.mode(), prefs)
    if 'lock' in changes:
        values[d.SHELL] = extensions(prefs['lock'], [LOCK])
    previous = d.snapshot(values)
    gtk = d.load(d.STATE / prefs['backup'] / 'before.json')['gtk']
    try:
        if changes.keys() & {'glassy', 'buttons'}:
            gtk4(prefs['glassy'], prefs['buttons'], gtk)
        d.update(values)
        d.save(state(), prefs)
    except Exception:
        d.restore_values(previous, EXTENSIONS)
        if changes.keys() & {'glassy', 'buttons'} and not CONFIG.is_symlink():
            gtk4(old['glassy'], old['buttons'], gtk)
        raise


def rollback():
    rec = d.active()
    prefs = config()
    folder = d.STATE / prefs['backup']
    before = manifest(folder)
    d.save(folder / ('pre-rollback-' + d.stamp() + '.json'),
           dict(prefs=prefs, settings=d.snapshot(before['settings']), gtk=d.read_file(CONFIG),
                pair=rec['pair'], city=d.read_file(weather.city_path())))
    managed = (*EXTENSIONS, *legacy_uuids(folder))
    d.restore_values(before['settings'], managed)
    wait_extensions_disabled(managed)
    for path, item in retired_shortcuts().items():
        if d.read_file(Path(path))['type'] == 'absent':
            d.write_file(Path(path), item)
    if not CONFIG.is_symlink():
        gtk4(False, False, before['gtk'])
    for path, item in before['files'].items():
        file = Path(path)
        if d.read_file(file) == item:
            file.unlink()
        elif file.exists():
            print('保留后续修改的文件', file)
    for ext in managed:
        directory = d.DATA / 'gnome-shell/extensions' / ext
        if directory.is_dir() and not any(directory.iterdir()):
            directory.rmdir()
    d.write_file(weather.city_path(), before['city'])
    d.write_file(weather.CACHE, before['cache'])
    if (before['cache']['type'] == 'absent' and weather.CACHE.parent.is_dir()
            and not any(weather.CACHE.parent.iterdir())):
        weather.CACHE.parent.rmdir()
    rec['pair'] = before['pair']
    d.save(d.ACTIVE, rec)
    state().unlink()
    d.refresh_desktop_db()
    print('已回退至升级前的 Aurora 1.0，备份保留于', folder)


def status():
    if not state().is_file():
        return True
    prefs = config()
    before = manifest(d.STATE / prefs['backup'])
    running = d.extensions()
    bad = [p for p, item in before['files'].items()
           if d.read_file(Path(p)) != item or not Path(p).exists()]
    gtk_data = CONFIG.read_bytes() if CONFIG.exists() and not CONFIG.is_symlink() else b''
    if (IMPORT in gtk_data) != prefs['glassy'] or (BUTTONS_IMPORT in gtk_data) != prefs.get('buttons', False):
        bad.append(str(CONFIG))
    print('Aurora 2.0 ·', themes.ACCENTS[prefs['accent']], '· Glassy', prefs['glassy'])
    for ext in EXTENSIONS:
        on = ext in d.get(d.SHELL, EXT_KEYS[0]) and ext not in d.get(d.SHELL, EXT_KEYS[1])
        print(ext, '已运行' if ext in running else '已启用，等待登录或检查扩展状态' if on else '已停用')
        if on != (ext != LOCK or prefs['lock']):
            bad.append(ext)
    if bad:
        print('请检查', *bad)
    return not bad
