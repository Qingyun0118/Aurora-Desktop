#!/usr/bin/python3
"""Fetch upstream assets and build local themes/icons on a fresh clone.

Idempotent: existing validated assets and build outputs are kept without network access.
"""
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile

from build import ASSETS, CURSOR, OUT, ROOT, SOURCE as ICON_SOURCE, build_icons, build_shell
import gallery
import themes

GTK_REPO = 'https://github.com/vinceliuice/WhiteSur-gtk-theme.git'
ICON_REPO = 'https://github.com/vinceliuice/WhiteSur-icon-theme.git'
BIBATA_URL = 'https://github.com/ful1e5/Bibata_Cursor/releases/download/v2.0.7/Bibata-Modern-Ice.tar.xz'
USER_THEME_UUID = 'user-theme@gnome-shell-extensions.gcampax.github.com'


def check_deps():
    missing_cmd = [cmd for cmd in ('git', 'curl', 'sassc', 'gnome-extensions')
                   if shutil.which(cmd) is None]
    missing_gi = []
    try:
        import gi
        for ns, ver in [('Gtk', '4.0'), ('Adw', '1'), ('GdkPixbuf', '2.0'), ('Gio', '2.0')]:
            try:
                gi.require_version(ns, ver)
            except ValueError:
                missing_gi.append(f'{ns}-{ver}')
    except ImportError:
        missing_gi.append('python3-gi')
    user_theme_dirs = [
        Path('/usr/share/gnome-shell/extensions') / USER_THEME_UUID,
        Path.home() / '.local/share/gnome-shell/extensions' / USER_THEME_UUID,
    ]
    has_user_theme = any(p.is_dir() for p in user_theme_dirs)
    if missing_cmd or missing_gi or not has_user_theme:
        problems = []
        if missing_cmd:
            problems.append('缺少命令：' + ', '.join(missing_cmd))
        if missing_gi:
            problems.append('缺少 GTK/Adwaita 绑定：' + ', '.join(missing_gi))
        if not has_user_theme:
            problems.append('缺少 GNOME User Themes 扩展（gnome-shell-extensions）')
        hint = ('sudo apt update && sudo apt install -y '
                'git curl sassc python3-gi gir1.2-gtk-4.0 gir1.2-adw-1 gnome-shell-extensions')
        raise RuntimeError('\n'.join(problems) + '\n请先安装系统依赖：\n  ' + hint)


def git_clone(url, dest):
    base = ['git', 'clone', '--depth', '1', url, str(dest)]
    proc = subprocess.run(base)
    if proc.returncode != 0:
        if dest.exists():
            shutil.rmtree(dest)
        subprocess.run(['git', '-c', 'http.version=HTTP/1.1', *base[1:]], check=True)


def fetch_whitesur_gtk():
    base_ok = all((ASSETS / 'base' / f'WhiteSur-{m}' / 'gnome-shell/gnome-shell.css').is_file()
                  and (ASSETS / 'base' / f'WhiteSur-{m}' / 'gtk-3.0/assets').is_dir()
                  for m in ('Light', 'Dark'))
    src_ok = ((ASSETS / 'gtk-src/sass/_gtk-base.scss').is_file()
              and (ASSETS / 'gtk-src/main/gtk-3.0/gtk-Light.scss').is_file())
    if base_ok and src_ok:
        print('WhiteSur GTK 素材已就绪，跳过下载。', flush=True)
        return
    ASSETS.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ASSETS) as tmp:
        work = Path(tmp)
        repo = work / 'WhiteSur-gtk-theme'
        print('正在拉取 WhiteSur GTK 主题源码…', flush=True)
        git_clone(GTK_REPO, repo)
        if not base_ok:
            stage = work / 'themes'
            stage.mkdir()
            subprocess.run(['bash', str(repo / 'install.sh'), '--dest', str(stage),
                            '--color', 'Light', '--color', 'Dark'], cwd=repo, check=True)
            base_dir = ASSETS / 'base'
            base_dir.mkdir(parents=True, exist_ok=True)
            for mode in ('Light', 'Dark'):
                dest = base_dir / f'WhiteSur-{mode}'
                if dest.exists():
                    shutil.rmtree(dest)
                shutil.copytree(stage / f'WhiteSur-{mode}', dest, symlinks=True)
            if (repo / 'COPYING').is_file():
                shutil.copy2(repo / 'COPYING', base_dir / 'COPYING')
        if not src_ok:
            gtk_src = ASSETS / 'gtk-src'
            if gtk_src.exists():
                shutil.rmtree(gtk_src)
            shutil.copytree(repo / 'src/sass', gtk_src / 'sass')
            shutil.copytree(repo / 'src/main/gtk-3.0', gtk_src / 'main/gtk-3.0')
    print('WhiteSur GTK 素材准备完成。', flush=True)


def fetch_whitesur_icons():
    if (ICON_SOURCE / 'install.sh').is_file() and (ICON_SOURCE / 'alternative/apps/scalable').is_dir():
        print('WhiteSur Alt 图标源码已就绪，跳过下载。', flush=True)
        return
    ASSETS.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ASSETS) as tmp:
        stage = Path(tmp) / 'WhiteSur-icon-theme'
        print('正在拉取 WhiteSur 图标主题源码…', flush=True)
        git_clone(ICON_REPO, stage)
        if ICON_SOURCE.exists():
            shutil.rmtree(ICON_SOURCE)
        stage.rename(ICON_SOURCE)
    print('WhiteSur 图标源码准备完成。', flush=True)


def fetch_cursor():
    target = ASSETS / CURSOR
    ptr = target / 'cursors/left_ptr'
    if ptr.is_file() and ptr.read_bytes()[:4] == b'Xcur':
        print('Bibata Modern Ice 光标已就绪，跳过下载。', flush=True)
        return
    ASSETS.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ASSETS) as tmp:
        work = Path(tmp)
        archive = work / 'Bibata-Modern-Ice.tar.xz'
        print('正在下载 Bibata Modern Ice 光标…', flush=True)
        subprocess.run(['curl', '--fail', '--location', '--silent', '--show-error',
                        '--proto', '=https', '--retry', '2', '--connect-timeout', '20',
                        '--max-time', '180', '-o', str(archive), BIBATA_URL], check=True)
        with tarfile.open(archive, 'r:xz') as tf:
            for member in tf.getmembers():
                dest = (work / member.name).resolve()
                if not dest.is_relative_to(work.resolve()):
                    raise ValueError(f'压缩包路径异常：{member.name}')
            tf.extractall(work)
        extracted = work / CURSOR
        if not (extracted / 'cursors/left_ptr').is_file():
            raise RuntimeError('Bibata 光标解压结构异常')
        if target.exists():
            shutil.rmtree(target)
        extracted.rename(target)
    print('Bibata Modern Ice 光标准备完成。', flush=True)


def fetch_wallpapers():
    gallery.WALL.mkdir(exist_ok=True)
    missing = []
    for key in gallery.SCENES:
        try:
            gallery.validate(gallery.image_path(key))
        except Exception:
            missing.append(key)
    if not missing:
        print(f'{len(gallery.SCENES)} 张官方壁纸已就绪，跳过下载。', flush=True)
        return
    print(f'正在从吉卜力官网下载 {len(missing)} 张壁纸…', flush=True)
    import concurrent.futures
    with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
        list(pool.map(gallery.download, missing))
    print(f'已验证 {len(gallery.SCENES)} 张官方壁纸。', flush=True)


def prepare_gdm_optional():
    import gdm
    if gdm.PREVIEW.is_file() and gdm.BUNDLE.is_file():
        return
    if not gdm.admin.YARU.is_file():
        return
    tools_ok = all(shutil.which(cmd) for cmd in ('cc', 'pkg-config', 'glib-compile-resources'))
    pixbuf_ok = tools_ok and subprocess.run(
        ['pkg-config', '--exists', 'gdk-pixbuf-2.0']).returncode == 0
    if not pixbuf_ok:
        print('提示：未检测到 GDM 资源构建依赖（gcc、pkg-config、libgdk-pixbuf-2.0-dev、'
              'libglib2.0-dev-bin），已跳过可选 GDM 预构建；不影响个人桌面使用。', flush=True)
        return
    try:
        gdm.prepare()
    except Exception as exc:
        print('提示：可选 GDM 资源预构建跳过：', exc, flush=True)


def run():
    check_deps()
    fetch_whitesur_gtk()
    fetch_whitesur_icons()
    fetch_cursor()
    fetch_wallpapers()
    OUT.mkdir(exist_ok=True)
    if any(not (OUT / f'Aurora-WhiteSur-{m}/gnome-shell/gnome-shell.css').is_file()
           for m in ('Light', 'Dark')):
        build_shell()
    else:
        print('基础 Shell 主题已就绪。', flush=True)
    build_icons()
    if any(not (themes.TARGET / themes.name(mode, accent) / 'gtk-3.0/gtk.css').is_file()
           for mode in themes.MODES for accent in themes.ACCENTS):
        print('正在编译 16 组 WhiteSur GTK 3 强调色变体…', flush=True)
        themes.gtk()
    else:
        print('16 组 GTK 3 强调色变体已就绪。', flush=True)
    prepare_gdm_optional()
    print('Aurora Desktop 构建准备已完成。', flush=True)


if __name__ == '__main__':
    try:
        run()
    except Exception as exc:
        print('Aurora Desktop setup：', exc, file=sys.stderr)
        sys.exit(1)
