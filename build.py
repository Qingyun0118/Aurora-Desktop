#!/usr/bin/python3
"""Prepare private theme copies inside this project. Never edit the upstream source."""
import argparse
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
ASSETS = ROOT / 'assets'
OUT = ROOT / 'build'
ICONS = 'Aurora-WhiteSur'
CURSOR = 'Bibata-Modern-Ice'
SOURCE = ASSETS / 'WhiteSur-icon-theme'
PALETTE = {
    'Light': ('rgba(22, 32, 51, 0.53)', 'rgba(246, 249, 255, 0.76)',
              'rgba(255, 255, 255, 0.68)', 'rgba(255, 255, 255, 0.24)',
              'rgba(28, 40, 60, 0.20)'),
    'Dark': ('rgba(12, 15, 25, 0.73)', 'rgba(27, 30, 40, 0.81)',
             'rgba(255, 255, 255, 0.19)', 'rgba(255, 255, 255, 0.10)',
             'rgba(255, 255, 255, 0.22)'),
}


def build_shell():
    for mode, colors in PALETTE.items():
        name = f'{ICONS}-{mode}'
        target = OUT / name
        if not target.exists():
            shutil.copytree(ASSETS / 'base' / ('WhiteSur-' + mode), target, symlinks=True)
        style = (ROOT / 'shell.css').read_text()
        for key, value in zip(('panel', 'dock', 'line', 'edge', 'divider'), colors):
            style = style.replace('@' + key, value)
        css = Path('gnome-shell/gnome-shell.css')
        original = (ASSETS / 'base' / ('WhiteSur-' + mode) / css).read_text()
        (target / css).write_text(original + '\n' + style)
        print(name, '就绪')


def check_alt(where):
    base = where / ICONS / 'apps/scalable'
    for app in ['file-manager', 'preferences-system', 'calc', 'org.gnome.Ptyxis', 'softwarecenter']:
        svg = app + '.svg'
        if (base / svg).read_bytes() != (SOURCE / 'alternative/apps/scalable' / svg).read_bytes():
            raise RuntimeError(f'{app} 未使用 Alt 版')
    for app in ['wechat', 'zotero', 'softwarecenter', 'org.gnome.Nautilus', 'org.gnome.Settings']:
        if not (base / (app + '.svg')).is_file():
            raise FileNotFoundError(app)


def build_icons():
    target = OUT / 'icons'
    if not target.exists():
        # Upstream clears any matching theme name, so give it an empty staging path.
        with tempfile.TemporaryDirectory(dir=OUT) as work:
            stage = Path(work) / 'icons'
            subprocess.run(['bash', str(SOURCE / 'install.sh'), '--alternative',
                            '--name', ICONS, '--dest', str(stage)], cwd=SOURCE, check=True)
            check_alt(stage)
            stage.rename(target)
    # These launchers already use named icons. Make the theme recognize their IDs.
    directory = target / ICONS / 'apps/scalable'
    changed = False
    for desktop, upstream in [('antigravity-app', 'antigravity'), ('chatgpt', 'openai')]:
        alias = directory / (desktop + '.svg')
        original = directory / (upstream + '.svg')
        if original.is_file() and not alias.exists() and not alias.is_symlink():
            alias.symlink_to(original.name)
            changed = True
    if changed:
        for name in [ICONS, ICONS + '-light', ICONS + '-dark']:
            subprocess.run(['gtk-update-icon-cache', '-f', str(target / name)], check=True)
    check_alt(target)
    print('WhiteSur Alt 图标已核对')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--shell-only', action='store_true')
    args = parser.parse_args()
    OUT.mkdir(exist_ok=True)
    build_shell()
    if not args.shell_only:
        build_icons()
