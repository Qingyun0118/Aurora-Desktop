"""Aurora appearance pages, hosted by the existing wallpaper window."""
import threading
from picker import Adw, Gtk, Gdk, Gio, GLib, GdkPixbuf, button, LABELS
import desktop as d
import gdm
import themes
import upgrade as u
import weather


def group(page, title, description=None):
    section = Adw.PreferencesGroup(title=title, description=description)
    page.add(section)
    return section


def row(section, title, subtitle='', widget=None):
    item = Adw.ActionRow(title=title, subtitle=subtitle, use_markup=False)
    if widget:
        widget.set_valign(Gtk.Align.CENTER)
        item.add_suffix(widget)
        item.set_activatable_widget(widget)
    section.add(item)
    return item


def background(task, done):
    def worker():
        try:
            result = task()
        except Exception as exc:
            GLib.idle_add(done, None, str(exc))
        else:
            GLib.idle_add(done, result, None)
    threading.Thread(target=worker, daemon=True).start()


class Center:
    def __init__(self, win, view, gallery):
        self.win = win
        self.prefs = {**u.DOCK_OPTIONS, **u.config()}
        win.set_title('Aurora · 外观设置')
        win.add_css_class('aurora-window')
        provider = Gtk.CssProvider()
        provider.load_from_path(str(themes.STYLES / 'center.css'))
        Gtk.StyleContext.add_provider_for_display(win.get_display(), provider,
                                                   Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)
        win.heading.set_title('Aurora · 外观设置')
        self.stack = Adw.ViewStack()
        view.set_content(self.stack)
        switcher = Adw.ViewSwitcher(stack=self.stack, policy=Adw.ViewSwitcherPolicy.NARROW,
                                   margin_top=6, margin_bottom=6, halign=Gtk.Align.CENTER)
        view.add_top_bar(switcher)
        pages = [
            ('settings', '外观', 'preferences-color-symbolic', self.appearance),
            ('weather', '状态栏', 'weather-few-clouds-symbolic', self.panel),
            ('dock', 'Dock', 'view-grid-symbolic', self.dock),
            ('files', '文件管理器', 'folder-symbolic', self.files),
            ('wallpapers', '壁纸', 'image-x-generic-symbolic', None),
            ('lock', '锁屏与登录', 'system-lock-screen-symbolic', self.login),
            ('backup', '备份与恢复', 'document-revert-symbolic', self.backups),
        ]
        for key, title, icon, setup in pages:
            page = Adw.PreferencesPage() if setup else gallery
            self.stack.add_titled_with_icon(page, key, title, icon)
            if setup:
                setup(page)

    def show(self, page):
        self.stack.set_visible_child_name(page)
        if page == 'weather':
            self.search.grab_focus()

    def sync(self):
        if not u.state().exists():
            return
        self.prefs = u.config()
        pair = d.active()['pair']
        for mode, picture in self.pictures.items():
            uri = pair.get(mode)
            if self.previews.get(mode) == uri:
                continue
            self.previews[mode] = uri
            path = Gio.File.new_for_uri(uri).get_path() if uri else None
            try:
                image = GdkPixbuf.Pixbuf.new_from_file_at_scale(path, 560, 360, True) if path else None
                picture.set_paintable(Gdk.Texture.new_for_pixbuf(image) if image else None)
            except GLib.Error:
                picture.set_paintable(None)
        for key, control in self.colors.items():
            control.set_icon_name('object-select-symbolic' if self.prefs['accent'] == key else 'image-missing')
            control.get_child().set_opacity(1 if self.prefs['accent'] == key else 0)
        self.accent_group.set_description('当前为' + themes.ACCENTS[self.prefs['accent']] +
                                          '，深浅色模式共用此选择。')
        for key, control in self.modes.items():
            if key == d.mode():
                control.add_css_class('suggested-action')
            else:
                control.remove_css_class('suggested-action')

    def set(self, message, **updates):
        return self.win.perform(lambda: u.configure(**updates), message)

    def appearance(self, page):
        section = group(page, '外观模式', '同时切换 WhiteSur 主题、图标、顶栏、Dock 和配对壁纸。')
        bar = Gtk.Box(spacing=12, homogeneous=True)
        section.add(bar)
        self.modes, self.pictures, self.previews = {}, {}, {}
        for key, label in LABELS.items():
            box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6)
            picture = Gtk.Picture(content_fit=Gtk.ContentFit.COVER, can_shrink=True)
            picture.set_size_request(110, 76)
            picture.set_overflow(Gtk.Overflow.HIDDEN)
            self.pictures[key] = picture
            box.append(Gtk.AspectFrame(ratio=2.6, obey_child=False, child=picture))
            box.append(Gtk.Label(label=label))
            control = Gtk.Button(child=box, tooltip_text='切换至' + label)
            control.add_css_class('aurora-mode')
            control.connect('clicked', lambda _, k=key: self.win.perform(
                lambda: d.switch(k), '已切换至' + LABELS[k]))
            self.modes[key] = control
            bar.append(control)
        self.accent_group = group(page, '强调色')
        colors = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, halign=Gtk.Align.CENTER,
                             column_spacing=8, row_spacing=10, min_children_per_line=4,
                             max_children_per_line=8, homogeneous=True)
        self.accent_group.add(colors)
        self.colors = {}
        for (key, label), color in zip(themes.ACCENTS.items(), themes.COLORS):
            control = Gtk.Button(tooltip_text=label, width_request=42, height_request=42)
            control.update_property([Gtk.AccessibleProperty.LABEL], [label])
            control.add_css_class('circular')
            provider = Gtk.CssProvider()
            provider.load_from_string(
                'button { background: ' + color + '; color: white; padding: 0;'
                'box-shadow: inset 0 0 0 1px rgba(0,0,0,0.10); }'
                'button:hover { box-shadow: inset 0 0 0 3px rgba(255,255,255,0.52); }')
            control.get_style_context().add_provider(provider, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)
            control.connect('clicked', lambda _, k=key: self.set('已应用' + themes.ACCENTS[k], accent=k))
            colors.append(control)
            self.colors[key] = control
        section = group(page, '窗口与 Dock')
        row(section, '窗口控制按钮', '右上角依次为最小化、最大化、关闭。兼容的 GTK 3 窗口使用 WhiteSur 按钮。')
        row(section, '自动隐藏', '指针移开后收起，全屏时禁用唤出与预览。',
            button('窗口预览', lambda: self.show('dock'), 'flat'))

    def dock(self, page):
        group1 = group(page, '悬停预览', '首次安装后请重新登录。悬停应用图标查看窗口，点击缩略图切换，全屏时停用。')
        group2 = group(page, '窗口透视', '指向缩略图可查看完整窗口。移开后恢复原画面，预览时不会切换焦点。')
        self.dock_rows = {}
        for section, key, label in [
            (group1, 'previews', '悬停显示窗口缩略图'),
            (group1, 'preview_delay', '弹出延迟（毫秒）'),
            (group1, 'preview_animation', '淡入上浮时长（毫秒）'),
            (group2, 'peek', '悬停透视窗口'),
            (group2, 'peek_delay', '透视延迟（毫秒）'),
            (group2, 'peek_opacity', '其他窗口不透明度（%）'),
        ]:
            if key in u.LIMITS:
                widget = Adw.SpinRow.new_with_range(0, u.LIMITS[key], 1 if key=='peek_opacity' else 10)
                widget.set_title(label)
                widget.set_value(self.prefs[key])
            else:
                widget = Adw.SwitchRow(title=label, active=self.prefs[key])
                widget.connect('notify::active', lambda *_: self.dock_sensitivity())
            section.add(widget)
            self.dock_rows[key] = widget
        self.dock_sensitivity()
        controls = Adw.PreferencesGroup()
        page.add(controls)
        bar = Gtk.Box(spacing=10, homogeneous=True)
        bar.append(button('恢复默认值', self.dock_defaults, 'pill'))
        bar.append(button('应用 Dock 设置', self.apply_dock, 'pill', 'suggested-action'))
        controls.add(bar)

    def dock_sensitivity(self):
        for key, widget in self.dock_rows.items():
            enabled = key == 'previews' or self.dock_rows['previews'].get_active()
            if key.startswith('peek_'):
                enabled = enabled and self.dock_rows['peek'].get_active()
            widget.set_sensitive(enabled)

    def dock_defaults(self):
        for key, widget in self.dock_rows.items():
            setter = widget.set_value if key in u.LIMITS else widget.set_active
            setter(u.DOCK_OPTIONS[key])
        self.apply_dock()

    def apply_dock(self):
        values = {k: int(w.get_value()) if k in u.LIMITS else w.get_active()
                  for k,w in self.dock_rows.items()}
        self.set('已更新 Dock 窗口预览', **values)

    def panel(self, page):
        city = weather.read(weather.city_path())
        self.city = group(page, '天气城市', city.get('label', '仅搜索你输入的城市，不使用系统定位。'))
        self.search = Adw.EntryRow(title='输入城市名或拼音')
        self.search.connect('entry-activated', lambda *_: self.lookup())
        self.find = button('搜索', self.lookup, 'suggested-action')
        self.find.set_valign(Gtk.Align.CENTER)
        self.search.add_suffix(self.find)
        self.city.add(self.search)
        self.results = []
        row(self.city, 'Open-Meteo · 摄氏度', '每 30 分钟刷新，断网显示上次结果，锁屏时暂停。首次安装后请重新登录。',
            button('清除城市', self.forget, 'flat'))
        panel = group(page, '顶部状态栏', '高度 28 像素。数值越小，透出的壁纸越多。')
        self.logo = Adw.SwitchRow(title='Ubuntu 标志', subtitle='关闭时显示原生工作区指示器',
                                  active=self.prefs['logo'])
        panel.add(self.logo)
        self.spins = {}
        for mode, label in LABELS.items():
            spin = Adw.SpinRow.new_with_range(0, 100, 1)
            spin.set_title(label + '背景不透明度（%）')
            spin.set_value(self.prefs[mode])
            self.spins[mode] = spin
            panel.add(spin)
        panel.add(button('应用状态栏样式', self.apply_panel, 'pill'))

    def apply_panel(self):
        self.set('已更新顶栏', logo=self.logo.get_active(),
                 **{k: int(w.get_value()) for k, w in self.spins.items()})

    def clear_results(self):
        for widget in self.results:
            self.city.remove(widget)
        self.results = []

    def lookup(self):
        if not self.find.get_sensitive():
            return
        self.clear_results()
        query = self.search.get_text().strip()
        self.find.set_sensitive(False)
        self.find.set_label('搜索中…')
        def done(cities, error):
            self.find.set_sensitive(True)
            self.find.set_label('搜索')
            if not cities:
                self.win.toasts.add_toast(Adw.Toast.new(
                    '搜索失败，请检查网络或城市名' if error else '没有找到城市，请尝试拼音'))
            for city in cities or []:
                widget = row(self.city, city['label'], widget=button(
                    '选择', lambda c=city: self.select(c), 'flat'))
                self.results.append(widget)
        background(lambda: weather.search(query), done)

    def select(self, city):
        def store():
            u.config()
            d.save(weather.city_path(), city)
            weather.CACHE.unlink(missing_ok=True)
        if self.win.perform(store, '已选择城市' if city else '已清除城市和天气缓存'):
            self.clear_results()
            self.city.set_description(city.get('label', '点击顶栏天气可选择城市。'))
            self.search.set_text('')

    def forget(self):
        self.select({})

    def switch(self, section, key, title, subtitle, message):
        widget = Adw.SwitchRow(title=title, subtitle=subtitle, active=self.prefs[key])
        def changed(*_):
            if widget.get_active() != self.prefs[key] and not self.set(message, **{key: widget.get_active()}):
                widget.set_active(self.prefs[key])
        widget.connect('notify::active', changed)
        section.add(widget)
        return widget

    def files(self, page):
        section = group(page, '文件管理器', '样式只应用于 Nautilus 主窗口，保留原生搜索、标签页和文件操作。')
        self.glassy = self.switch(section, 'glassy', 'Glassy 玻璃质感',
            '侧栏渐变、轻分隔线和强调色选中项。关闭即可恢复原生样式。',
            '已更新样式，文件管理器下次完整启动时生效')
        row(section, '生效时间', 'GTK 4 在应用启动时读取样式。请等文件传输结束后再退出并重新打开文件管理器。')

    def login(self, page):
        section = group(page, '日常锁屏 · Super + L', '沿用当前壁纸和 GNOME 原生模糊，保留登录验证。')
        self.lock_switch = self.switch(section, 'lock', 'WhiteSur 锁屏样式',
            '轻字重时钟、圆形头像和半透明密码框。新安装的扩展首次使用前需要重新登录。',
            '已更新锁屏设置')
        def loaded(active, error):
            if u.LOCK in (active or []):
                self.lock_switch.set_subtitle('扩展已加载 · 轻字重时钟、圆形头像和半透明密码框')
        background(d.extensions, loaded)
        section = group(page, '开机与注销登录', '管理员授权后对整台电脑生效，不会中断当前会话。')
        if gdm.PREVIEW.exists():
            preview = Gtk.Picture.new_for_filename(str(gdm.PREVIEW))
            preview.set_content_fit(Gtk.ContentFit.COVER)
            preview.set_size_request(250, 145)
            preview.set_can_shrink(True)
            frame = Gtk.AspectFrame(ratio=3.6, obey_child=False, child=preview)
            frame.set_overflow(Gtk.Overflow.HIDDEN)
            frame.add_css_class('card')
            section.add(frame)
        self.admin = button('安装', self.gdm_action, 'suggested-action')
        self.login_row = row(section, '《魔女宅急便》· 琪琪夜飞', widget=self.admin)
        self.gdm_status()

    def gdm_status(self):
        active = gdm.active()
        self.admin.set_label('恢复' if active else '安装')
        self.login_row.set_subtitle('已选择 Aurora 登录主题' if active else '当前使用系统登录主题')

    def gdm_action(self):
        op = 'restore' if gdm.active() else 'install'
        self.admin.set_sensitive(False)
        self.admin.set_label('等待授权…')
        def done(result, error):
            self.admin.set_sensitive(True)
            self.gdm_status()
            if error:
                dialog = Adw.AlertDialog(heading='未能切换登录主题', body=error)
                dialog.add_response('ok', '关闭')
                dialog.present(self.win)
            else:
                self.win.toasts.add_toast(Adw.Toast.new('已更新，下次进入登录界面时生效'))
        background(lambda: gdm.change(op), done)

    def backups(self, page):
        section = group(page, '恢复个人桌面', '保留项目文件和历史备份。整机登录主题可在「锁屏与登录」中单独恢复。')
        row(section, 'Aurora 1.0', '恢复升级前的主题、扩展和壁纸组合。',
            button('回退…', lambda: self.win.confirm_restore(rollback=True)))
        row(section, '原始 Ubuntu 桌面', '撤回两个版本的个人设置，恢复最初的主题、应用图标和 Dock。',
            button('还原…', self.win.confirm_restore, 'destructive-action'))
        section = group(page, '备份位置')
        row(section, '升级前', str(d.STATE / self.prefs['backup']))
        row(section, '首次安装前', str(d.STATE / d.active()['backup']))
