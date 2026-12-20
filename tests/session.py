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
import upgrade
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
assert settings.get_property('gtk-theme-name') == desk.theme_values(desk.mode())[desk.INTERFACE]['gtk-theme']
assert settings.get_property('gtk-icon-theme-name') == desk.theme_values(desk.mode())[desk.INTERFACE]['icon-theme']
assert settings.get_property('gtk-cursor-theme-name') == desk.CURSOR
assert settings.get_property('gtk-cursor-theme-size') == 24
for name, (icon, source) in desk.PINS.items():
    if not source.is_file() and not (desk.APPS / name).exists():
        continue
    launcher = GioUnix.DesktopAppInfo.new(name)
    path = desk.APPS / name
    assert launcher.get_filename() == str(path)
    assert launcher.get_icon().to_string() == icon
    assert desk.entry(source.read_text(), icon) == path.read_text(), name
    print(name, '图标已替换，启动方式保持原样')
if upgrade.state().is_file():
    for old in upgrade.LEGACY_APPS:
        assert not (desk.APPS / old).exists(), old
    app = GioUnix.DesktopAppInfo.new(upgrade.MAIN_APP)
    assert app.should_show()
    assert app.get_icon().get_file().get_path() == str(desk.APP_ICON)
    assert set(app.list_actions()) == {'Toggle', 'Wallpapers', 'Dock', 'Weather'}
    print('Aurora 统一入口及四个右键操作已核对')
for name in ([upgrade.MAIN_APP] if upgrade.state().is_file() else upgrade.LEGACY_APPS):
    subprocess.run(['desktop-file-validate', str(desk.APPS / name)], check=True)
    assert GioUnix.DesktopAppInfo.new(name).get_filename() == str(desk.APPS / name)
for name in ['org.gnome.Nautilus','org.gnome.Settings','org.gnome.Ptyxis','org.gnome.Calculator',
             'zotero','softwarecenter','wechat','chatgpt','antigravity-app',
             'preferences-desktop-theme','preferences-desktop-wallpaper']:
    icon = theme.lookup_icon(name, None, 44, 1, Gtk.TextDirection.LTR, Gtk.IconLookupFlags.FORCE_REGULAR)
    resolved = Path(icon.get_file().get_path()).resolve(strict=True)
    assert resolved.is_relative_to(desk.OUT/'icons'), (name,resolved)
print('本机 GTK、图标、启动器与壁纸检查通过。')
