import Clutter from 'gi://Clutter';
import GLib from 'gi://GLib';
import Gio from 'gi://Gio';
import St from 'gi://St';
import Pango from 'gi://Pango';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';

const DOCK = 'ubuntu-dock@ubuntu.com';
const clamp = (x, min, max) => Math.min(max, Math.max(min, x));
const transition = Clutter.AnimationMode.EASE_OUT_QUAD;

function listen(list, source, name, fn) {
    list.push([source, source.connect(name, fn)]);
}

function disconnect(list) {
    for (const [source, id] of list.splice(0))
        source.disconnect(id);
}

export default class Previews extends Extension {
    enable() {
        this._signals = [];
        this._managerLinks = [];
        this._boxes = [];
        this._icons = new Map();
        this._windows = [];
        this._timers = new Map();
        this._interface = new Gio.Settings({schema_id: 'org.gnome.desktop.interface'});
        const path = GLib.build_filenamev([GLib.get_user_state_dir(), 'aurora-desktop', 'v2.json']);
        this._file = Gio.File.new_for_path(path);
        this._watch = this._file.monitor_file(Gio.FileMonitorFlags.NONE, null);
        listen(this._signals, this._watch, 'changed', () => this._later('settings', 65, () => this._read()));
        listen(this._signals, Main.overview, 'showing', () => this._close());
        listen(this._signals, global.display, 'in-fullscreen-changed', () => this._close());
        listen(this._signals, global.display, 'notify::focus-window', () => this._close());
        listen(this._signals, global.workspace_manager, 'active-workspace-changed', () => this._close());
        listen(this._signals, Main.extensionManager, 'extension-state-changed', (_, ext) => {
            if (ext.uuid === DOCK)
                this._findDock();
        });
        this._read();
    }

    _cancel(key) {
        const id = this._timers.get(key);
        if (id)
            GLib.Source.remove(id);
        this._timers.delete(key);
    }

    _later(key, ms, fn) {
        this._cancel(key);
        const id = GLib.timeout_add(GLib.PRIORITY_DEFAULT, ms, () => {
            this._timers.delete(key);
            try {
                fn();
            } catch (error) {
                this._close();
                console.warn('Aurora preview: ' + error.message);
            }
            return GLib.SOURCE_REMOVE;
        });
        this._timers.set(key, id);
    }

    _read() {
        this._close();
        try {
            const [, bytes] = this._file.load_contents(null);
            const prefs = JSON.parse(new TextDecoder().decode(bytes));
            this._opts = {
                enabled: prefs.previews === true,
                delay: clamp(prefs.preview_delay ?? 250, 0, 2000),
                duration: clamp(prefs.preview_animation ?? 150, 0, 500),
                peek: prefs.peek !== false,
                peekDelay: clamp(prefs.peek_delay ?? 400, 0, 2000),
                opacity: clamp(prefs.peek_opacity ?? 15, 0, 100),
            };
        } catch {
            this._opts = {enabled: false};
        }
        this._findDock();
    }

    // Ubuntu Dock 105 exports its manager. Do not patch its prototypes or files.
    async _findDock() {
        const ticket = this._ticket = {};
        const ext = Main.extensionManager.lookup(DOCK);
        if (!this._opts.enabled || !ext?.stateObj || ext.state !== 1) {
            this._detach();
            return;
        }
        try {
            const module = await import(ext.dir.get_child('extension.js').get_uri());
            if (this._ticket !== ticket)
                return;
            const manager = module.dockManager;
            if (!manager || this._manager === manager)
                return;
            this._detach();
            this._manager = manager;
            listen(this._managerLinks, manager, 'docks-ready', () => this._bind());
            listen(this._managerLinks, manager, 'docks-destroyed', () => this._clearIcons());
            listen(this._managerLinks, manager, 'destroy', () => this._detach());
            this._bind();
        } catch (e) {
            if (this._ticket === ticket) {
                this._detach();
                console.warn('Aurora: Ubuntu Dock unavailable: ' + e.message);
            }
        }
    }

    _bind() {
        this._clearIcons();
        for (const dock of this._manager.constructor.allDocks) {
            const box = dock.dash._box;
            for (const signal of ['child-added', 'child-removed'])
                listen(this._boxes, box, signal, () => this._later('sync', 30, () => this._sync()));
            listen(this._boxes, dock, 'hiding', () => this._close());
            listen(this._boxes, box, 'destroy', () => this._clearIcons());
        }
        this._sync();
    }

    _sync() {
        const present = new Set();
        for (const dock of this._manager.constructor.allDocks) {
            for (const icon of dock.dash.getAppIcons()) {
                if (!icon.getInterestingWindows)
                    continue;
                present.add(icon);
                if (this._icons.has(icon))
                    continue;
                const signals = [];
                this._icons.set(icon, signals);
                listen(signals, icon, 'notify::hover', () => this._hover(dock, icon));
                listen(signals, icon, 'clicked', () => this._close());
                listen(signals, icon, 'menu-state-changed', (_, open) => {
                    if (open)
                        this._close(false);
                });
                listen(signals, icon, 'destroy', () => this._forget(icon));
                if (icon._draggable)
                    listen(signals, icon._draggable, 'drag-begin', () => this._close());
            }
        }
        for (const icon of this._icons.keys()) {
            if (!present.has(icon))
                this._forget(icon);
        }
    }

    _forget(icon) {
        if (this._source === icon)
            this._close();
        disconnect(this._icons.get(icon) ?? []);
        this._icons.delete(icon);
    }

    _clearIcons() {
        this._cancel('sync');
        this._close();
        disconnect(this._boxes);
        for (const icon of this._icons.keys())
            this._forget(icon);
    }

    _detach() {
        this._clearIcons();
        disconnect(this._managerLinks);
        this._manager = null;
    }

    _allowed(dock) {
        const monitor = Main.layoutManager.monitors[dock.monitorIndex];
        return this._opts.enabled && monitor && !monitor.inFullscreen &&
            !Main.overview.visible && !Main.sessionMode.isLocked &&
            !Main.sessionMode.isGreeter && Main.modalCount === 0;
    }

    _hover(dock, icon) {
        if (!icon.hover) {
            if (this._source === icon)
                this._leave();
            return;
        }
        if (this._source === icon) {
            this._cancel('hide');
            return;
        }
        this._close();
        if (!this._allowed(dock) || !icon.getInterestingWindows().length)
            return;
        this._source = icon;
        this._later('open', this._opts.delay, () => {
            if (!icon.hover || !this._allowed(dock) || icon._menu?.isOpen || icon._previewMenu?.isOpen)
                return this._close();
            this._show(dock, icon);
        });
    }

    _leave() {
        if (!this._popup)
            return this._close();
        this._later('hide', 165, () => {
            if (!this._popup?.hover && !this._source?.hover)
                this._close();
        });
    }

    _show(dock, icon) {
        const windows = icon.getInterestingWindows().filter(w => w.get_compositor_private() && !w.is_skip_taskbar());
        if (!windows.length)
            return this._close();
        const monitor = Main.layoutManager.monitors[dock.monitorIndex];
        const scale = St.ThemeContext.get_for_stage(global.stage).scale_factor;
        const limit = monitor.width - 32 * scale;
        const width = Math.floor(clamp((limit - 22 * scale) / windows.length - 20 * scale,
            145 * scale, 232 * scale));
        const height = Math.round(width * 0.6);
        const dark = this._interface.get_string('color-scheme') === 'prefer-dark';
        const tiles = new St.BoxLayout({style_class: 'aurora-preview' + (dark ? ' aurora-dark' : '')});
        const popup = this._popup = new St.ScrollView({
            reactive: true, track_hover: true, overlay_scrollbars: true,
            hscrollbar_policy: St.PolicyType.AUTOMATIC, vscrollbar_policy: St.PolicyType.NEVER,
        });
        popup.add_child(tiles);
        this._dock = dock;
        for (const win of windows) {
            const source = win.get_compositor_private();
            const ratio = Math.min(width / Math.max(1, source.width), height / Math.max(1, source.height));
            const clone = new Clutter.Clone({source, width: Math.round(source.width * ratio),
                height: Math.round(source.height * ratio)});
            const column = new St.BoxLayout({orientation: Clutter.Orientation.VERTICAL, width});
            column.add_child(new St.Bin({child: clone, width, height,
                x_align: Clutter.ActorAlign.CENTER, y_align: Clutter.ActorAlign.CENTER}));
            const title = new St.Label({text: win.get_title() || icon.app.get_name(),
                style_class: 'aurora-caption', width});
            title.clutter_text.ellipsize = Pango.EllipsizeMode.END;
            title.clutter_text.set_line_alignment(Pango.Alignment.CENTER);
            column.add_child(title);
            const tile = new St.Button({child: column, style_class: 'aurora-tile', track_hover: true,
                can_focus: true, accessible_name: title.text});
            tiles.add_child(tile);
            listen(this._windows, win, 'unmanaged', () => this._close());
            tile.connect('notify::hover', () => {
                this._endPeek();
                if (tile.hover && this._opts.peek) {
                    this._later('peek', this._opts.peekDelay, () => {
                        if (tile.hover && this._allowed(dock))
                            this._peek(win);
                    });
                }
            });
            tile.connect('clicked', () => {
                const ok = this._allowed(dock);
                this._close();
                if (ok && win.get_compositor_private())
                    Main.activateWindow(win);
            });
        }
        popup.connect('notify::hover', () => {
            if (popup !== this._popup)
                return;
            if (popup.hover)
                this._cancel('hide');
            else
                this._leave();
        });
        Main.layoutManager.addChrome(popup);
        const [x, y] = icon.get_transformed_position();
        const [iconWidth] = icon.get_transformed_size();
        const w = Math.min(limit, tiles.get_preferred_width(-1)[1]);
        const h = tiles.get_preferred_height(w)[1];
        popup.set_size(w, h);
        popup.set_position(Math.round(clamp(x + iconWidth / 2 - w / 2, monitor.x + 12 * scale,
            monitor.x + monitor.width - w - 12 * scale)), Math.round(y - h - 7 * scale));
        const item = icon.get_parent();
        if (item?.hideLabel) {
            dock.dash._itemMenuStateChanged(item, true);
            this._held = true;
        }
        popup.opacity = 0;
        popup.translation_y = 7 * scale;
        popup.ease({opacity: 255, translation_y: 0, mode: transition, duration: this._opts.duration});
    }

    // A wallpaper clone at 85% leaves 15% of the scene visible. A second,
    // full-size clone shows the selected window, including minimized windows.
    // Never unminimize, restack, hide, or change any real window's opacity.
    _peek(win) {
        const source = win.get_compositor_private();
        const background = Main.layoutManager._backgroundGroup;
        if (!source || !background)
            return;
        const layer = this._layer = new St.Widget({reactive: false, opacity: 0,
            layout_manager: new Clutter.FixedLayout(), width: global.stage.width, height: global.stage.height});
        Main.uiGroup.insert_child_above(layer, global.window_group);
        for (const bg of background.get_children()) {
            const [x, y] = bg.get_transformed_position();
            const [width, height] = bg.get_transformed_size();
            layer.add_child(new Clutter.Clone({source: bg, x, y, width, height,
                opacity: Math.round(255 * (100 - this._opts.opacity) / 100)}));
        }
        const rect = win.get_buffer_rect();
        layer.add_child(new Clutter.Clone({source, x: rect.x, y: rect.y,
            width: rect.width, height: rect.height}));
        layer.ease({opacity: 255, duration: this._opts.duration, mode: transition});
    }

    _endPeek() {
        this._cancel('peek');
        this._layer?.destroy();
        this._layer = null;
    }

    _close(release = true) {
        this._cancel('open');
        this._cancel('hide');
        this._endPeek();
        disconnect(this._windows);
        const popup = this._popup;
        this._popup = null;
        this._source = null;
        if (popup) {
            Main.layoutManager.removeChrome(popup);
            popup.destroy();
        }
        const dock = this._dock;
        const held = this._held;
        this._held = false;
        this._dock = null;
        if (release && held)
            dock.dash.emit('menu-closed');
    }

    disable() {
        this._ticket = null;
        this._watch.cancel();
        disconnect(this._signals);
        this._detach();
        for (const key of this._timers.keys())
            this._cancel(key);
        this._watch = this._file = this._interface = null;
    }
}
