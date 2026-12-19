import Clutter from 'gi://Clutter';
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import St from 'gi://St';
import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import * as PanelMenu from 'resource:///org/gnome/shell/ui/panelMenu.js';
import * as Util from 'resource:///org/gnome/shell/misc/util.js';

const root = @PROJECT@;
const EVERY = 1800;

export default class Weather extends Extension {
    enable() {
        this._button = new PanelMenu.Button(0.5, 'Aurora 天气');
        const box = new St.BoxLayout({style: 'spacing: 4px;'});
        this._icon = new St.Icon({style_class: 'system-status-icon', icon_name: 'weather-few-clouds-symbolic'});
        this._label = new St.Label({text: '', y_align: Clutter.ActorAlign.CENTER});
        box.add_child(this._icon);
        box.add_child(this._label);
        this._button.add_child(box);
        Main.panel.addToStatusArea(this.uuid, this._button, 1, 'center');
        this._button.menu.connect('open-state-changed', (menu, open) => {
            if (open && this._empty) {
                menu.close();
                this._choose();
            }
        });
        this._net = Gio.NetworkMonitor.get_default();
        this._signal = this._net.connect('notify::network-available', () => {
            this._refresh(this._net.network_available ? 'refresh' : 'cached');
        });
        const path = GLib.build_filenamev([GLib.get_user_state_dir(), 'aurora-desktop', 'city.json']);
        const file = Gio.File.new_for_path(path);
        this._monitor = file.monitor_file(Gio.FileMonitorFlags.NONE, null);
        this._monitor.connect('changed', () => this._refresh('check'));
        this._empty = !file.query_exists(null);
        this._render({});
        this._refresh('check');
    }

    _choose() {
        Util.spawn([root + '/aurora', 'weather']);
    }

    _cancel() {
        if (this._timer)
            GLib.Source.remove(this._timer);
        this._timer = 0;
        this._proc?.force_exit();
        this._proc = null;
    }

    async _refresh(action) {
        this._cancel();
        if (this._empty && action !== 'check')
            return;
        let proc;
        let next = EVERY;
        try {
            proc = Gio.Subprocess.new(['/usr/bin/python3', root + '/weather.py',
                this._net.network_available ? action : 'cached'], Gio.SubprocessFlags.STDOUT_PIPE);
            this._proc = proc;
            const output = await new Promise((resolve, reject) => {
                proc.communicate_utf8_async(null, null, (source, result) => {
                    try {
                        const [, text] = source.communicate_utf8_finish(result);
                        resolve(text);
                    } catch (e) {
                        reject(e);
                    }
                });
            });
            if (this._proc !== proc)
                return;
            const result = JSON.parse(output);
            this._empty = !result.city;
            result.offline ||= !this._net.network_available;
            this._render(result);
            if (action === 'check' && result.updated && !result.offline)
                next = Math.min(EVERY, Math.max(5, result.updated + EVERY - Math.floor(Date.now() / 1000)));
        } catch (error) {
            if (proc && this._proc !== proc)
                return;
            console.warn('Aurora weather: ' + error.message);
        }
        this._proc = null;
        if (!this._empty) {
            this._timer = GLib.timeout_add_seconds(GLib.PRIORITY_DEFAULT, next, () => {
                this._timer = 0;
                this._refresh('refresh');
                return GLib.SOURCE_REMOVE;
            });
        }
    }

    _render(data) {
        const menu = this._button.menu;
        menu.removeAll();
        const line = text => menu.addAction(text, () => {}).setSensitive(false);
        this._icon.icon_name = data.icon || 'weather-few-clouds-symbolic';
        this._label.text = data.temps ? data.temps[0] + '°C' : '';
        this._label.visible = !!data.temps;
        if (data.city) {
            line(data.city.label);
            if (data.temps) {
                const [temp, feels, high, low] = data.temps;
                line(data.title + '  ' + temp + '°C    体感 ' + feels + '°C');
                line('最高 ' + high + '°    最低 ' + low + '°');
                const time = GLib.DateTime.new_from_unix_local(data.updated).format('%m-%d %H:%M');
                line((data.offline ? '离线缓存' : '更新于') + '  ' + time);
            } else {
                line('暂时无法获取天气');
            }
            menu.addAction('立即刷新', () => this._refresh('refresh'));
        }
        menu.addAction(data.city ? '更换城市…' : '选择城市…', () => this._choose());
        menu.addAction('天气数据 · Open-Meteo', () => Util.spawn(['xdg-open', 'https://open-meteo.com/']));
    }

    disable() {
        this._net.disconnect(this._signal);
        this._monitor.cancel();
        this._cancel();
        this._button.destroy();
        this._button = this._net = this._monitor = this._icon = this._label = null;
    }
}
