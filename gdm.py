"""Build and verify using the desktop account. Authorize only system deployment."""
import hashlib
from pathlib import Path
import subprocess
import tempfile
from xml.etree import ElementTree as ET

from build import ROOT, OUT
import gdm_admin as admin

PREVIEW = OUT / 'aurora-login.png'
BUNDLE = OUT / 'aurora-gdm.gresource'


def active():
    return admin.LINK.resolve() == admin.DEST


def prepare():
    OUT.mkdir(exist_ok=True)
    original = admin.resources(admin.YARU)
    with tempfile.TemporaryDirectory(dir=OUT) as tmp:
        work = Path(tmp)
        program = work / 'render'
        flags = subprocess.check_output(['pkg-config', '--cflags', '--libs', 'gdk-pixbuf-2.0'],
                                        text=True).split()
        subprocess.run(['cc', '-Wall', '-Wextra', '-O2', ROOT / 'login-background.c',
                        '-o', program, *flags], check=True)
        image = work / 'login.png'
        subprocess.run([program, ROOT / 'wallpapers/majo011.jpg', image], check=True)
        data = {**original, admin.IMAGE: image.read_bytes()}
        data[admin.CSS] += b'\n' + (ROOT / 'styles/gdm.css').read_bytes()
        xml = ET.Element('gresources')
        group = ET.SubElement(xml, 'gresource', prefix='/')
        for index, (name, contents) in enumerate(data.items()):
            filename = str(index)
            (work / filename).write_bytes(contents)
            ET.SubElement(group, 'file', alias=name.lstrip('/')).text = filename
        ET.ElementTree(xml).write(work / 'theme.xml')
        subprocess.run(['glib-compile-resources', 'theme.xml', '--target', 'gdm.gresource'],
                       cwd=work, check=True)
        admin.verify(work / 'gdm.gresource', original)
        image.replace(PREVIEW)
        (work / 'gdm.gresource').replace(BUNDLE)
    print('已验证 Yaru 原始资源', len(original), '项，登录背景', PREVIEW, flush=True)


def change(action):
    if action == 'install' and active():
        print('已选择 Aurora 登录主题')
        return
    args = ['/usr/bin/pkexec', '/usr/bin/python3', '-I', str(ROOT / 'gdm_admin.py'), action]
    data = b''
    if action == 'install':
        prepare()
        data = BUNDLE.read_bytes()
        args.append(hashlib.sha256(data).hexdigest())
    result = subprocess.run(args, input=data, capture_output=True)
    if result.returncode:
        reason = result.stderr.decode(errors='replace').strip()
        if 'setuid root' in reason or 'no new privileges' in reason.lower():
            raise RuntimeError('此运行环境不支持系统提权。请从 Ubuntu 应用菜单打开「Aurora · 外观设置」'
                               '，在「锁屏与登录」中授权。\n' + reason)
        raise RuntimeError('GDM 操作未完成，需本机管理员授权。\n' + reason)
    if active() != (action == 'install'):
        raise RuntimeError('请核对 GDM 选择')
    print('已选择 Aurora 登录主题' if active() else '已恢复系统登录主题')
