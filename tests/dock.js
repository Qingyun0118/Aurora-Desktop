// Run the installed Ubuntu Dock logic with a simulated pointer and monitor.
// This is a logic test. It neither modifies the Shell nor injects real input.
const {Gio, GLib} = imports.gi;
const path = '/usr/share/gnome-shell/extensions/ubuntu-dock@ubuntu.com/docking.js';
const source = new TextDecoder().decode(GLib.file_get_contents(path)[1]);
const schema = Gio.Settings.new('org.gnome.shell.extensions.dash-to-dock');
const values = {};
for (const key of schema.settings_schema.list_keys()) {
    values[key.replace(/-([a-z])/g, (_, letter) => letter.toUpperCase())] =
        schema.get_value(key).deepUnpack();
}
const DockManager = {settings: values};
const Main = {overview: {visible: false, visibleTarget: false}, modalCount: 0};
const Shell = {ActionMode: {NORMAL: 1, OVERVIEW: 2}};
const Utils = {supportsExtendedBarriers: () => true};
const Layout = {PressureBarrier: class {
    connectObject(signal, handler) { this.fire = handler; }
}};
const State = {SHOWN: 1, HIDDEN: 2, HIDING: 3, SHOWING: 4};
const nothing = () => {};
const dock = {
    dash: {requiresVisibility: false}, _box: {hover: false}, _monitor: {inFullscreen: false},
    _intellihide: {enable: nothing, disable: nothing, getOverlapStatus: () => false},
    _restoreUnredirect: nothing, _removeAnimations: nothing, emit: nothing,
    add_style_class_name: nothing, remove_style_class_name: nothing,
    _animateIn() {this._dockState = State.SHOWN;},
    _animateOut(time, delay) {this._dockState = State.HIDDEN; this.delay = delay;},
    _onPressureSensed() {this._show();},
};
for (const name of ['_updateVisibilityMode','_updateDashVisibility','_hoverChanged',
                    '_show','_hide','_updatePressureBarrier','_dockDwellTimeout',
                    '_onOverviewShowing','_onOverviewHidden']) {
    const start = source.indexOf('    ' + name + '() {');
    const end = source.indexOf('\n    }', start);
    if (start < 0 || end < 0) throw Error('Ubuntu Dock source changed: ' + name);
    // Only use the named methods in the system-installed extension.
    dock[name] = eval('({' + source.slice(start, end + 6) + '})')[name];
}
function check(condition, description) {
    if (!condition) throw Error('Failed: ' + description);
    print('OK  ' + description);
}
dock._updateVisibilityMode();
dock._updatePressureBarrier();
check(dock._dockState === State.HIDDEN, 'Empty desktop starts hidden');
dock._pressureBarrier.fire();
check(dock._dockState === State.SHOWN, 'Pressure on bottom edge opens dock');
dock._box.hover = true;
dock._hoverChanged();
check(dock._dockState === State.SHOWN, 'Hover keeps dock open');
dock._box.hover = false;
dock._hoverChanged();
check(dock._dockState === State.HIDDEN && dock.delay === 0.2, 'Leave queues hide after 200 ms');
dock._intellihide.getOverlapStatus = () => true;
dock._updateDashVisibility();
check(dock._dockState === State.HIDDEN, 'Maximized window, pointer away');
dock._monitor.inFullscreen = true;
dock._pressureBarrier.fire();
check(dock._dockState === State.HIDDEN, 'Fullscreen blocks pressure');
dock._dockDwellTimeout();
check(dock._dockState === State.HIDDEN, 'Fullscreen blocks fallback edge dwell');
dock._onOverviewShowing();
check(dock._dockState === State.SHOWN, 'Overview shows dock');
dock._onOverviewHidden();
check(dock._dockState === State.HIDDEN, 'Return from overview hides dock');
check(!values.hotkeysShowDock && !values.showDockUrgentNotify, 'No extra hotkey or urgent popups');
