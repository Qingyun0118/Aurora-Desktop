"""A disposable headless Shell with a private session bus, home and display."""
import os
from pathlib import Path
import tempfile
import shutil
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root))
if '--inside' not in sys.argv:
    with tempfile.TemporaryDirectory() as tmp:
        env = {k:v for k,v in os.environ.items() if k in ('PATH','LANG','USER','LOGNAME','XDG_DATA_DIRS')}
        env.update(HOME=tmp, XDG_DATA_HOME=tmp+'/share', XDG_CACHE_HOME=tmp+'/cache', LANG='zh_CN.UTF-8',
                   XDG_CONFIG_HOME=tmp+'/config', XDG_STATE_HOME=tmp+'/state', XDG_RUNTIME_DIR=tmp,
                   XDG_CURRENT_DESKTOP='ubuntu:GNOME', XDG_SESSION_TYPE='wayland', GSETTINGS_BACKEND='keyfile',
                   LIBGL_ALWAYS_SOFTWARE='1', AURORA_SHELL_TEST=tmp, NO_AT_BRIDGE='1')
        # A D-Bus activated helper may keep inherited stdout open past Shell exit.
        with tempfile.TemporaryFile(mode='w+') as log:
            result=subprocess.run(['dbus-run-session','--',sys.executable,__file__,'--inside'],
                                  env=env,stdout=log,stderr=subprocess.STDOUT,text=True,timeout=55)
            log.seek(0)
            result.stdout=log.read()
        if '--preview' in sys.argv:
            for target in Path(tmp).glob('aurora-*.png'):
                shutil.copyfile(target,root/'build'/target.name)
        print('\n'.join(l[:330] for l in result.stdout.splitlines() if any(word in l for word in (
            'Aurora', 'AURORA_TEST', 'JS ERROR', 'St-WARNING', 'CRITICAL', 'Traceback', 'Error:',
            'aurora-previews@', 'JS WARNING', 'JS LOG')) and not l.startswith('dbus-daemon'))[-3600:])
        print('\n'.join(line for line in result.stdout.splitlines() if 'AURORA_TEST panel' in line))
        if ('AURORA_TEST panel-light true' not in result.stdout or 'AURORA_TEST panel-dark true' not in result.stdout
                or 'AURORA_TEST locked true' not in result.stdout or 'AURORA_TEST desktop true' not in result.stdout
                or 'AURORA_TEST resumed true' not in result.stdout or 'St-WARNING' in result.stdout
                or 'AURORA_TEST gdm true' not in result.stdout or 'AURORA_TEST peek true' not in result.stdout
                or 'AURORA_TEST restored true' not in result.stdout or 'AURORA_TEST clicked true' not in result.stdout
                or 'AURORA_TEST fullscreen true' not in result.stdout or 'AURORA_TEST single true' not in result.stdout
                or 'AURORA_TEST changed true' not in result.stdout or 'AURORA_TEST defaults true' not in result.stdout
                or 'Aurora preview:' in result.stdout or 'JS ERROR' in result.stdout):
            sys.exit(1)
        sys.exit(result.returncode)

assert os.environ['AURORA_SHELL_TEST']==str(Path.home())==os.environ['XDG_RUNTIME_DIR']
assert Path.home().parent == Path(tempfile.gettempdir())
import desktop as d
import upgrade as u
import themes
import time
import weather
themes.TARGET=Path.home()/'themes-test'
(Path.home()/'Desktop').mkdir(exist_ok=True)
pair={k:d.image_path(v).as_uri() for k,v in d.DEFAULTS.items()}
d.save(d.ACTIVE,dict(root=str(root),backup='test',files={},pair=pair))
d.restore_pair()
(d.DATA/'icons').mkdir(parents=True, exist_ok=True)
for folder in (root/'build/icons').glob('Aurora-WhiteSur*'):
    (d.DATA/'icons'/folder.name).symlink_to(folder)
d.extensions=lambda:[d.EXT,d.DOCK_EXT]
d.update({d.SHELL:{'enabled-extensions':[d.DOCK_EXT,d.EXT], 'disable-user-extensions':False,
                   'disabled-extensions':['tiling-assistant@ubuntu.com','ding@rastersoft.com']},
          d.DOCK:d.DOCK_VALUES})
u.install()
u.configure(light=15, dark=30)
# Probe the isolated Shell only. Nothing here is part of the deployed extensions.
probe = d.DATA / 'gnome-shell/extensions/aurora-shell-check@test'
probe.mkdir()
shutil.copyfile(root/'build/aurora-gdm.gresource',probe/'sample.gresource')
d.save(probe/'metadata.json', {'uuid':probe.name, 'name':'Test', 'description':'Temporary',
                               'shell-version':['50'], 'session-modes':['user','unlock-dialog']})
(probe / 'extension.js').write_text("""
import GLib from 'gi://GLib';
import Gio from 'gi://Gio';
import St from 'gi://St';
import Shell from 'gi://Shell';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';
let started = false;
const later = (wait, cb) => GLib.timeout_add(GLib.PRIORITY_DEFAULT, wait, () => {
    cb();
    return GLib.SOURCE_REMOVE;
});
const weather = () => Main.panel.statusArea['aurora-weather@aurora-desktop.local'];
function inspectPanel(mode, expected) {
    const button = Main.panel.statusArea.activities;
    const alpha = Main.panel.get_theme_node().get_background_color().alpha;
    const dots = button.get_first_child().get_children().map(w =>
        w.get_first_child().get_theme_node().get_background_color().alpha);
    const good = Math.abs(alpha - 255 * expected) < 2 && dots.length > 0 &&
        dots.every(value => value === 0) && !!button.get_theme_node().get_background_image();
    console.log('AURORA_TEST panel-' + mode + ' ' + good, global.sessionMode, alpha, dots.join(','));
}
async function screenshot(name) {
    const file = Gio.File.new_for_path(GLib.get_home_dir() + '/aurora-' + name + '.png');
    const stream = file.create(Gio.FileCreateFlags.NONE, null);
    await new Shell.Screenshot().screenshot(false, stream);
    stream.close(null);
}
export default class Probe extends Extension {
    disable() {}
    enable() {
        if (started) return;
        started = true;
        later(1200, () => Main.overview.hide());
        later(2200, () => screenshot('center'));
        later(5600, () => screenshot('dock'));
        later(8200, () => screenshot('files'));
        later(8650, () => {
            const ext = Main.extensionManager.lookup('aurora-previews@aurora-desktop.local').stateObj;
            const dock = ext._manager?.constructor.allDocks[0];
            const icon = dock?.dash.getAppIcons().find(i => i.getInterestingWindows().length === 1);
            if (!icon) return;
            dock._box.set_hover(true);
            later(280, () => {
                icon.set_hover(true);
                later(450, () => {
                    const rect = ext._popup;
                    const [x] = icon.get_transformed_position();
                    const [width] = icon.get_transformed_size();
                    console.log('AURORA_TEST single ' + (!!rect && Math.abs(rect.x + rect.width/2 - x - width/2) < 2));
                    icon.set_hover(false);
                    dock._box.set_hover(false);
                });
            });
        });
        later(12400, () => {
            const ext = Main.extensionManager.lookup('aurora-previews@aurora-desktop.local').stateObj;
            const dock = ext._manager?.constructor.allDocks[0];
            const icon = dock?.dash.getAppIcons().find(i => i.getInterestingWindows().length >= 2);
            console.log('AURORA_TEST dock', !!dock, ext._icons.size, !!icon, Main.modalCount);
            if (!icon) return;
            const wins = icon.getInterestingWindows();
            const initial = global.display.focus_window;
            const opacities = wins.map(w => w.get_compositor_private().opacity);
            dock._box.set_hover(true);
            later(300, () => {
                icon.set_hover(true);
                later(500, () => {
                    const popup = ext._popup;
                    console.log('AURORA_TEST popup', !!popup, ext._held, icon.hover, ext._allowed(dock));
                    if (!popup) return;
                    const tiles = popup.get_children().find(child => child.has_style_class_name?.('aurora-preview'));
                    screenshot('previews');
                    const tile = tiles.get_last_child();
                    popup.set_hover(true);
                    icon.set_hover(false);
                    tile.set_hover(true);
                    later(700, () => {
                        console.log('AURORA_TEST peek ' + (!!ext._layer && tiles.get_n_children() === 2 &&
                            initial === global.display.focus_window && wins.every((w,i) =>
                                w.get_compositor_private().opacity === opacities[i])), ext._layer?.get_n_children());
                        screenshot('peek');
                        later(220, () => {
                            tile.set_hover(false);
                            popup.set_hover(false);
                            dock._box.set_hover(false);
                            later(300, () => {
                                console.log('AURORA_TEST restored ' +
                                    (!ext._popup && !ext._layer && !ext._held && initial === global.display.focus_window));
                                dock._box.set_hover(true);
                                later(280, () => {
                                    icon.set_hover(true);
                                    later(500, () => {
                                        const list = ext._popup.get_children().find(c => c.has_style_class_name?.('aurora-preview'));
                                        list.get_last_child().emit('clicked', 1);
                                        icon.set_hover(false);
                                        dock._box.set_hover(false);
                                        later(360, () => {
                                            const target = wins[wins.length - 1];
                                            console.log('AURORA_TEST clicked ' + (global.display.focus_window === target && !ext._popup));
                                            target.make_fullscreen();
                                            later(700, () => {
                                                console.log('AURORA_TEST fullscreen ' + (!ext._allowed(dock) && !ext._popup && !ext._layer));
                                                target.unmake_fullscreen();
                                            });
                                        });
                                    });
                                });
                            });
                        });
                    });
                });
            });
        });
        for (const [delay, label, expected] of [[18700, 'changed', 310], [20400, 'defaults', 250]]) {
            later(delay, () => {
                const ext = Main.extensionManager.lookup('aurora-previews@aurora-desktop.local').stateObj;
                console.log('AURORA_TEST ' + label + ' ' + (ext._opts.delay === expected), ext._opts.delay);
            });
        }
        later(2600, () => {
            inspectPanel('light', 0.15);
            const theme = this._theme = new Gio.Settings({schema_id: 'org.gnome.shell.extensions.user-theme'});
            theme.connect('changed::name', () => {
                if (theme.get_string('name').includes('-Dark-'))
                    later(530, () => inspectPanel('dark', 0.30));
            });
            let p = Main.panel;
            const logo = p.statusArea.activities.get_theme_node().get_background_image();
            const temp = weather()?.get_first_child()?.get_last_child()?.text;
            console.log('AURORA_TEST desktop ' + (p.height === 28 && !!logo && temp === '16°C'),
                p.height, logo?.get_path(), temp, p._centerBox.width, p._rightBox.width);
            Main.sessionMode.pushMode('unlock-dialog');
            later(1150, () => {
                let lock = Main.extensionManager.lookup('aurora-lock@aurora-desktop.local');
                console.log('AURORA_TEST locked ' + (!weather() && lock?.state === 1), lock?.state);
                Main.sessionMode.popMode('unlock-dialog');
                later(1400, () => {
                    console.log('AURORA_TEST resumed ' + !!weather());
                    const resource = Gio.Resource.load(this.path + '/sample.gresource');
                    Gio.resources_register(resource);
                    const theme = St.ThemeContext.get_for_stage(global.stage).get_theme();
                    const css = Gio.File.new_for_uri('resource:///org/gnome/shell/theme/gdm.css');
                    theme.load_stylesheet(css);
                    const group = new St.Widget({name: 'lockDialogGroup', width: 1280, height: 720});
                    Main.uiGroup.add_child(group);
                    const uri = group.get_theme_node().get_background_image()?.get_uri();
                    console.log('AURORA_TEST gdm ' + !!uri?.endsWith('/aurora-login.png'), uri);
                    group.destroy();
                    theme.unload_stylesheet(css);
                    Gio.resources_unregister(resource);
                });
            });
        });
    }
}
""")
d.update({d.SHELL:{'enabled-extensions':d.get(d.SHELL,'enabled-extensions') + [probe.name]}})
city=dict(name='Example',label='Example',latitude=0,longitude=0)
d.save(weather.city_path(),city)
d.save(weather.CACHE,dict(city=city,updated=int(time.time()),temps=[16,15,23,8],
                          title='多云',icon='weather-few-clouds-symbolic'))
proc=subprocess.Popen(['gnome-shell','--headless','--wayland','--no-x11','--virtual-monitor','1536x864',
                       '--wayland-display','aurora-test','--mode=ubuntu'])
try:
    for _ in range(20):
        time.sleep(.5)
        if proc.poll() is not None:
            raise RuntimeError(f'headless shell exited {proc.returncode}')
        active=subprocess.run(['gnome-extensions','list','--active'],capture_output=True,text=True).stdout
        if all(ext in active for ext in (d.EXT, *u.EXTENSIONS)):
            break
    print('Active:', active, flush=True)
    for ext in u.EXTENSIONS:
        subprocess.run(['gnome-extensions','info',ext])
    assert all(ext in active for ext in (d.EXT, *u.EXTENSIONS))
    settings = subprocess.Popen([str(root/'aurora'), 'settings'],
        env=dict(os.environ,WAYLAND_DISPLAY='aurora-test',GDK_BACKEND='wayland'))
    time.sleep(3.9)
    subprocess.run([str(root/'aurora'), 'dock'], timeout=5, check=True,
        env=dict(os.environ,WAYLAND_DISPLAY='aurora-test',GDK_BACKEND='wayland'))
    time.sleep(2.1)
    if settings.poll() is not None:
        raise RuntimeError('settings launcher exited prematurely')
    settings.terminate()
    settings.wait(timeout=5)
    files = subprocess.Popen(['nautilus','--new-window',os.environ['HOME']],
        env=dict(os.environ,WAYLAND_DISPLAY='aurora-test',GDK_BACKEND='wayland'))
    time.sleep(4.2)
    subprocess.Popen(['nautilus','--new-window',str(Path.home()/'share')],
        env=dict(os.environ,WAYLAND_DISPLAY='aurora-test',GDK_BACKEND='wayland'))
    time.sleep(7.2)
    u.configure(preview_delay=310)
    time.sleep(1.65)
    u.configure(preview_delay=250)
    time.sleep(1.8)
    if files.poll() is None:
        files.terminate()
        files.wait(timeout=5)
    d.switch('dark')
    time.sleep(3.5)
    d.switch('light')
    time.sleep(.8)
finally:
    if proc.poll() is None:
        proc.terminate()
        proc.wait(timeout=6)
