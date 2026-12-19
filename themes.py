"""Compile upstream GTK 3 variants in isolation and keep both Shell slots ready."""
from pathlib import Path
import shutil
import re
import subprocess
import tempfile

from build import ASSETS, ICONS, OUT, ROOT
from desktop import atomic

STYLES = ROOT / 'styles'
TARGET = OUT / 'v2'
ACCENTS = dict(blue='蓝色', purple='紫色', pink='粉色', red='红色',
               orange='橙色', yellow='黄色', green='绿色', grey='灰色')
COLORS = ['#0860f2', '#9a57a3', '#e55e9c', '#ed5f5d', '#e9873a', '#f3ba4b',
          '#79b757', '#8c8c8c']
MODES = ('light', 'dark')


def name(mode, variant):
    return f'Aurora2-{mode.title()}-{variant}'


def link(path, target):
    if path.is_symlink() and path.resolve() == target.resolve():
        return
    if not target.exists():
        raise FileNotFoundError(target)
    path.symlink_to(target)


def gtk():
    TARGET.mkdir(parents=True, exist_ok=True)
    source = ROOT.parent / 'WhiteSur-gtk-theme/src'
    with tempfile.TemporaryDirectory(dir=TARGET) as tmp:
        work = Path(tmp)
        for subdir in ['sass', 'main/gtk-3.0']:
            shutil.copytree(source / subdir, work / subdir)
        options = work / 'sass/_theme-options.scss'
        options.with_name('_theme-options-temp.scss').write_text(
            options.read_text().replace("'stable'", "'glassy'"))
        base = (work / 'sass/_gtk-base.scss').read_text()
        for accent, color in zip(ACCENTS, COLORS):
            theme = 'default' if accent == 'blue' else accent
            (work / 'sass/_gtk-base-temp.scss').write_text(
                base.replace("$theme: 'default'", f"$theme: '{theme}'"))
            for mode in reversed(MODES):
                original = ASSETS / 'base' / ('WhiteSur-' + mode.title())
                dest = TARGET / name(mode, accent) / 'gtk-3.0'
                dest.mkdir(parents=True, exist_ok=True)
                link(dest.parent / 'gtk-2.0', original / 'gtk-2.0')
                for part in ('assets', 'windows-assets'):
                    link(dest / part, original / 'gtk-3.0' / part)
                css = subprocess.check_output(['sassc', '-t', 'expanded',
                                               work / f'main/gtk-3.0/gtk-{mode.title()}.scss'])
                if not (dest / 'assets/thumbnail-frame.png').exists():
                    css = css.replace(b'border-image: url("assets/thumbnail-frame.png") 3 3 6 4;',
                                      b'border-width: 1px; border-color: alpha(currentColor, 0.15);')
                for url in set(re.findall(r'url\("([^"]+)"\)', css.decode())):
                    if not (dest / url).is_file():
                        raise FileNotFoundError(dest / url)
                if b'@define-color theme_selected_bg_color ' + color.encode() not in css.lower():
                    raise RuntimeError(f'WhiteSur 配色核对失败 {accent}')
                atomic(dest / 'gtk.css', css, 0o644)
                link(dest / 'gtk-dark.css', TARGET / name('dark', accent) / 'gtk-3.0/gtk.css')


def shell(prefs, slot):
    for mode, tint, menu in [('light', '22, 32, 51', '248, 249, 253'),
                             ('dark', '12, 15, 25', '39, 42, 51')]:
        dest = TARGET / name(mode, slot) / 'gnome-shell'
        dest.mkdir(parents=True, exist_ok=True)
        original = OUT / (ICONS + '-' + mode.title()) / 'gnome-shell'
        for asset in original.iterdir():
            if asset.name != 'gnome-shell.css':
                link(dest / asset.name, asset)
        link(dest / 'ubuntu.svg', STYLES / 'ubuntu.svg')
        css = (original / 'gnome-shell.css').read_text() + '\n' + (STYLES / 'panel.css').read_text()
        css = css.replace('@tint', f"rgba({tint}, {prefs[mode]/100:.2f})")
        css = css.replace('@menu', f'rgba({menu}, 0.93)')
        if prefs['logo']:
            css += (STYLES / 'logo.css').read_text()
        atomic(dest / 'gnome-shell.css', css.encode(), 0o644)


def build(prefs):
    if any(not (TARGET / name(mode, a) / 'gtk-3.0/gtk.css').is_file()
           for mode in MODES for a in ACCENTS):
        gtk()
    for slot in ('A', 'B'):
        shell(prefs, slot)
    return [TARGET / name(m, a) for m in MODES for a in (*ACCENTS, 'A', 'B')]


if __name__ == '__main__':
    gtk()
