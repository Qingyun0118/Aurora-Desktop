"""Small administrator entry point. No project imports or user-supplied paths."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

NAME = 'gdm-theme.gresource'
LINK = Path('/usr/share/gnome-shell') / NAME
YARU = LINK.parent / 'theme/Yaru/gnome-shell-theme.gresource'
DEST = Path('/usr/local/share/aurora-desktop') / NAME
BACKUP = Path('/var/lib/aurora-desktop')
STATE = BACKUP / 'selection.json'
ALT = ['/usr/bin/update-alternatives']
PREFIX = '/org/gnome/shell/theme/'
CSS = PREFIX + 'gdm.css'
IMAGE = PREFIX + 'aurora-login.png'


def alt(*args):
    return subprocess.check_output(ALT + list(map(str, args)), text=True,
                                   env={'LC_ALL': 'C', 'PATH': '/usr/sbin:/usr/bin:/sbin:/bin'})


def selection():
    text = alt('--query', NAME)
    fields = dict(line.split(': ', 1) for line in text.split('\n\n')[0].splitlines())
    if fields.get('Link') != str(LINK) or fields.get('Status') not in ('auto', 'manual'):
        raise RuntimeError('不支持的 GDM alternatives 配置')
    if LINK.resolve(strict=True) != Path(fields['Value']).resolve(strict=True):
        raise RuntimeError('GDM 链接和选择状态不一致')
    return dict(mode=fields['Status'], path=fields['Value'], query=text)


def resources(file):
    def call(*args):
        return subprocess.check_output(['/usr/bin/gresource', *args])
    paths = call('list', file).decode().splitlines()
    return {p: call('extract', file, p) for p in paths}


def verify(file, original):
    new = resources(file)
    if new.keys() != original.keys() | {IMAGE} or not new[IMAGE].startswith(b'\x89PNG\r\n\x1a\n'):
        raise RuntimeError('登录资源清单或背景无效')
    for key, data in original.items():
        if key == CSS:
            if not new[key].startswith(data) or IMAGE.encode() not in new[key][len(data):]:
                raise RuntimeError('登录样式不完整')
        elif new[key] != data:
            raise RuntimeError(f'资源校验失败 {key}')


def write(path, data, mode):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as handle:
        handle.write(data)
        os.fchmod(handle.fileno(), mode)
        handle.flush()
        os.fsync(handle.fileno())
    os.replace(handle.name, path)


def restore():
    if not STATE.is_file():
        raise RuntimeError('未发现 Aurora 登录主题的恢复记录')
    previous = json.loads(STATE.read_text())
    old = Path(previous['path'])
    if old != YARU or not old.is_file():
        raise RuntimeError('原系统主题不可用，请检查 Yaru 软件包和备份')
    current = selection()
    if current['path'] not in (str(DEST), str(old)):
        raise RuntimeError('管理员已选择其他登录主题，保留现有选择')
    if current['mode'] != previous['mode'] or current['path'] != str(old):
        if previous['mode'] == 'auto':
            alt('--auto', NAME)
        else:
            alt('--set', NAME, old)
    if LINK.resolve() == DEST:
        raise RuntimeError('原选择未恢复，保留 Aurora 资源')
    if 'Alternative: ' + str(DEST) + '\n' in selection()['query']:
        alt('--remove', NAME, DEST)
    final = selection()
    if final['mode'] != previous['mode'] or final['path'] != str(old):
        raise RuntimeError('系统候选列表有变化，请检查 alternatives 及备份')
    DEST.unlink(missing_ok=True)
    STATE.replace(BACKUP / 'last-restored.json')


def install(payload, digest):
    prior = selection()
    if prior['path'] != str(YARU) or STATE.exists() or DEST.exists() or DEST.is_symlink():
        raise RuntimeError('GDM 已安装自定义主题或存在未恢复的记录，停止覆盖')
    if str(DEST) in prior['query']:
        raise RuntimeError('存在同名候选主题')
    if len(payload) > 16 * 1024 * 1024 or hashlib.sha256(payload).hexdigest() != digest:
        raise ValueError('登录资源传输校验失败')
    BACKUP.mkdir(parents=True, exist_ok=True, mode=0o700)
    DEST.parent.mkdir(parents=True, exist_ok=True, mode=0o755)
    original = YARU.read_bytes()
    prior['sha256'] = hashlib.sha256(original).hexdigest()
    write(BACKUP / (prior['sha256'] + '.gresource'), original, 0o600)
    write(STATE, json.dumps(prior).encode(), 0o600)
    try:
        write(DEST, payload, 0o644)
        verify(DEST, resources(YARU))
        alt('--install', LINK, NAME, DEST, '5')
        alt('--set', NAME, DEST)
        if selection()['path'] != str(DEST):
            raise RuntimeError('切换失败')
    except (Exception, KeyboardInterrupt):
        restore()
        raise


if __name__ == '__main__':
    if os.geteuid() != 0:
        sys.exit('此操作需要管理员授权')
    if sys.argv[1:] == ['restore']:
        restore()
    elif len(sys.argv) == 3 and sys.argv[1] == 'install':
        install(sys.stdin.buffer.read(16 * 1024 * 1024 + 1), sys.argv[2])
    else:
        sys.exit('未知登录主题操作')
