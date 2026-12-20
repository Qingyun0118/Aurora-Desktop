"""A native GTK 4 / libadwaita wallpaper chooser, alive only while the window is open."""
import gi
from pathlib import Path
import sys

gi.require_version('Gtk', '4.0')
gi.require_version('Adw', '1')
from gi.repository import Adw, Gtk, Gio, Gdk, GdkPixbuf, GLib

import desktop as desk
import upgrade
from gallery import SCENES, image_path

LABELS = {'light': '浅色', 'dark': '深色'}


def button(title, action, *classes):
    widget = Gtk.Button(label=title)
    for name in classes:
        widget.add_css_class(name)
    widget.connect('clicked', lambda *_: action())
    return widget


class Window(Adw.ApplicationWindow):
    def __init__(self, app, lock, page='wallpapers'):
        super().__init__(application=app, title='Aurora · 选择壁纸',
                         default_width=850, default_height=685)
        Gtk.IconTheme.get_for_display(self.get_display()).add_search_path(str(desk.APP_ICON.parent))
        self.set_icon_name(desk.APP_ICON.stem)
        self.lock = lock
        self.cards = {}
        self.toasts = Adw.ToastOverlay()
        view = Adw.ToolbarView()
        self.set_content(self.toasts)
        self.toasts.set_child(view)
        top = Adw.HeaderBar()
        self.heading = Adw.WindowTitle(title='Aurora · 选择壁纸')
        top.set_title_widget(self.heading)
        self.toggle = button('切换外观', self.change_mode, 'flat')
        top.pack_start(self.toggle)
        menu = Gio.Menu()
        for identifier, title, handler in [
            ('pair', '恢复上次的壁纸组合', self.reset_pair),
            ('restore', '还原安装前的桌面…', self.confirm_restore)
        ]:
            action = Gio.SimpleAction.new(identifier, None)
            action.connect('activate', handler)
            self.add_action(action)
            menu.append(title, 'win.' + identifier)
        top.pack_end(Gtk.MenuButton(icon_name='open-menu-symbolic', menu_model=menu,
                                   tooltip_text='更多选项'))
        view.add_top_bar(top)
        scroll = Gtk.ScrolledWindow(hscrollbar_policy=Gtk.PolicyType.NEVER)
        view.set_content(scroll)
        body = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12,
                       margin_top=16, margin_bottom=24, margin_start=22, margin_end=22)
        scroll.set_child(Adw.Clamp(child=body, maximum_size=1060, tightening_threshold=900))
        intro = Gtk.Box(spacing=8)
        self.label = Gtk.Label(xalign=0, hexpand=True, wrap=True)
        self.label.add_css_class('title-2')
        intro.append(self.label)
        intro.append(button('选择本地图片…', self.open_image, 'pill', 'suggested-action'))
        body.append(intro)
        hint = Gtk.Label(label='点击图片即可应用。浅色和深色会分别记住你的选择。',
                         xalign=0, wrap=True)
        hint.add_css_class('dim-label')
        body.append(hint)
        for choice in LABELS:
            title = Gtk.Label(label=LABELS[choice] + '推荐', xalign=0, margin_top=8)
            title.add_css_class('heading')
            body.append(title)
            grid = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, homogeneous=True,
                               column_spacing=8, row_spacing=8, min_children_per_line=5,
                               max_children_per_line=5)
            body.append(grid)
            for key, (film, scene, style) in SCENES.items():
                if style != choice:
                    continue
                path = image_path(key)
                image = GdkPixbuf.Pixbuf.new_from_file_at_scale(str(path), 480, 260, True)
                picture = Gtk.Picture(paintable=Gdk.Texture.new_for_pixbuf(image),
                                      content_fit=Gtk.ContentFit.COVER, can_shrink=True)
                picture.set_size_request(112, 72)
                frame = Gtk.AspectFrame(ratio=1.85, obey_child=False, child=picture)
                frame.set_overflow(Gtk.Overflow.HIDDEN)
                frame.add_css_class('card')
                column = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=4)
                column.append(frame)
                caption = Gtk.Label(label=scene, margin_top=4)
                caption.add_css_class('heading')
                column.append(caption)
                movie = Gtk.Label(label=film)
                movie.add_css_class('caption')
                movie.add_css_class('dim-label')
                column.append(movie)
                item = Gtk.Button(child=column, tooltip_text=f'《{film}》 · {scene}')
                item.add_css_class('flat')
                item.connect('clicked', lambda _, p=path: self.select(p))
                self.cards[path.as_uri()] = (item, caption, scene)
                grid.append(item)
        self.subscriptions = []
        for schema, key in [(desk.INTERFACE, 'color-scheme'),
                            (desk.BACKGROUND, 'picture-uri'), (desk.BACKGROUND, 'picture-uri-dark')]:
            obj = desk.settings(schema)
            hook = obj.connect('changed::' + key, lambda *_: self.refresh())
            self.subscriptions.append((obj, hook))
        self.connect('close-request', self.close_signals)
        self.center = None
        if upgrade.state().is_file():
            from settings_ui import Center
            view.set_content(None)
            self.center = Center(self, view, scroll)
            self.center.show(page)
        self.refresh()

    def close_signals(self, *_):
        for obj, hook in self.subscriptions:
            obj.disconnect(hook)
        self.subscriptions.clear()
        return False

    def refresh(self):
        choice = desk.mode()
        if self.center:
            self.center.sync()
        current = desk.get(desk.BACKGROUND, desk.KEYS[choice])
        self.heading.set_subtitle('当前为' + LABELS[choice] + '模式')
        self.toggle.set_label('切换到' + ('深色' if choice == 'light' else '浅色'))
        name = self.cards[current][2] if current in self.cards else '自选图片'
        self.label.set_label(LABELS[choice] + '壁纸 · ' + name)
        for uri, (item, caption, scene) in self.cards.items():
            caption.set_label(('✓ ' if uri == current else '') + scene)
            if uri == current:
                item.add_css_class('accent')
            else:
                item.remove_css_class('accent')

    def perform(self, func, message):
        try:
            with self.lock():
                func()
            self.refresh()
            self.toasts.add_toast(Adw.Toast.new(message))
            return True
        except Exception as exc:
            dialog = Adw.AlertDialog(heading='未能完成操作', body=str(exc))
            dialog.add_response('ok', '关闭')
            dialog.present(self)
            return False

    def select(self, path):
        self.perform(lambda: desk.choose(path), '已更新' + LABELS[desk.mode()] + '壁纸')

    def change_mode(self):
        new = 'dark' if desk.mode() == 'light' else 'light'
        self.perform(lambda: desk.switch(new), '已切换到' + LABELS[new] + '模式')

    def open_image(self):
        chooser = Gtk.FileDialog(title='选择壁纸')
        images = Gtk.FileFilter()
        images.set_name('图片')
        images.add_pixbuf_formats()
        filters = Gio.ListStore.new(Gtk.FileFilter)
        filters.append(images)
        chooser.set_filters(filters)
        chooser.open(self, None, self.chosen)

    def chosen(self, dialog, result):
        try:
            selected = dialog.open_finish(result).get_path()
            if selected:
                self.select(Path(selected))
            else:
                self.toasts.add_toast(Adw.Toast.new('请选择本地文件'))
        except GLib.Error as exc:
            if not exc.matches(Gtk.dialog_error_quark(), Gtk.DialogError.DISMISSED):
                self.toasts.add_toast(Adw.Toast.new(str(exc)))

    def reset_pair(self, *_):
        self.perform(desk.restore_pair, '已恢复上次的两张壁纸')

    def confirm_restore(self, *_):
        import gdm
        try:
            gdm_note = ('注意：系统开机登录界面（GDM）当前为 Aurora 主题，个人桌面还原后请在'
                        '「锁屏与登录」页点击「恢复」，或运行 ./aurora gdm-restore 单独还原。'
                        if gdm.active() else '系统登录主题当前已是默认状态，无需额外恢复。')
        except OSError:
            gdm_note = '系统登录主题独立管理，可用 ./aurora gdm-restore 恢复。'
        dialog = Adw.AlertDialog(heading='还原安装前的桌面？',
            body='这会还原主题、Dock、光标、壁纸、GTK 4 样式、扩展和应用图标，并移除 Aurora 入口。'
                 '项目文件和历史备份将保留。\n\n' + gdm_note)
        dialog.add_response('cancel', '取消')
        dialog.add_response('restore', '还原桌面')
        dialog.set_default_response('cancel')
        dialog.set_close_response('cancel')
        dialog.set_response_appearance('restore', Adw.ResponseAppearance.DESTRUCTIVE)
        def response(_, answer):
            if answer == 'restore' and self.perform(desk.restore, '已还原桌面'):
                self.close()
        dialog.connect('response', response)
        dialog.present(self)


def run(lock, page='wallpapers'):
    app = Adw.Application(application_id='local.aurora.Wallpapers',
                          flags=Gio.ApplicationFlags.HANDLES_COMMAND_LINE)
    def command(application, cli):
        target = cli.get_arguments()[-1]
        win = application.get_active_window() or Window(application, lock, target)
        if win.center:
            win.center.show(target)
        win.present()
        return 0
    app.connect('command-line', command)
    return app.run([sys.argv[0], page])
