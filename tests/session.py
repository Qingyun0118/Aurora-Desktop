"""Read-only verification in the user's GNOME session."""
from pathlib import Path
import sys
import subprocess
sys.path.insert(0,str(Path(__file__).resolve().parent.parent))
import gi
gi.require_version('Gtk', '4.0')
gi.require_version('Gdk', '4.0')
from gi.repository import Gdk, GioUnix, Gtk
import desktop as desk
from build import check_alt

if not desk.status():
    raise SystemExit(1)
record = desk.active()
original = desk.load(desk.STATE / record['backup'] / 'before.json')
if desk.get(desk.SHELL,'favorite-apps') != original['favorites']:
    print('Dock 收藏列表已在安装后发生变化。')
desk.validate_assets()
check_alt(desk.OUT / 'icons')
settings = Gtk.Settings.get_default()
theme = Gtk.IconTheme.get_for_display(Gdk.Display.get_default())
for key in ['theme-name', 'icon-theme-name', 'cursor-theme-name', 'cursor-theme-size']:
    print(key,settings.get_property('gtk-' + key))
assert settings.get_property('gtk-theme-name') == desk.ICONS + '-' + desk.mode().title()
assert settings.get_property('gtk-icon-theme-name') == desk.ICONS + '-' + desk.mode()
assert settings.get_property('gtk-cursor-theme-name') == desk.CURSOR
assert settings.get_property('gtk-cursor-theme-size') == 24
for name, (icon, source) in desk.PINS.items():
    launcher = GioUnix.DesktopAppInfo.new(name)
    path = desk.APPS / name
    assert launcher.get_filename() == str(path)
    assert launcher.get_icon().to_string() == icon
    assert desk.entry(source.read_text(), icon) == path.read_text(), name
    print(name, '图标已替换，启动方式保持原样')
for name in ['aurora-wallpapers.desktop', 'aurora-toggle.desktop']:
    subprocess.run(['desktop-file-validate', str(desk.APPS / name)], check=True)
    assert GioUnix.DesktopAppInfo.new(name).get_filename() == str(desk.APPS / name)
for name in ['org.gnome.Nautilus','org.gnome.Settings','org.gnome.Ptyxis','org.gnome.Calculator',
             'zotero','softwarecenter','wechat','chatgpt','antigravity-app',
             'preferences-desktop-theme','preferences-desktop-wallpaper']:
    icon = theme.lookup_icon(name, None, 44, 1, Gtk.TextDirection.LTR, Gtk.IconLookupFlags.FORCE_REGULAR)
    resolved = Path(icon.get_file().get_path()).resolve(strict=True)
    assert resolved.is_relative_to(desk.OUT/'icons'), (name,resolved)
print('本机 GTK、图标、启动器与壁纸检查通过。')
