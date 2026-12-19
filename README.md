# Aurora Desktop 2.0

适用于这台 Ubuntu 26.04.1、GNOME Shell 50.1、Wayland 笔记本。Aurora 通过本机的 User Themes 和 Ubuntu Dock 105 应用外观，命令执行完成后退出。壁纸窗口关闭后不保留后台进程。

## 日常使用

按 Super 键，搜索 **Aurora**。

- **Aurora**（统一外观设置入口）集中管理外观、状态栏、Dock、文件管理器、壁纸、锁屏与登录、备份与恢复；不再分散显示多个 Aurora 图标。
  - **点击打开**：进入 7 页统一控制中心，窗口左上角随时可一键切换深浅色，壁纸页包含 10 张吉卜力剧照和本地图片选择，右上角菜单可恢复上次壁纸组合或还原安装前的桌面。
  - **右键菜单快捷操作**：支持直接「切换深浅色」「选择壁纸」「Dock 与窗口预览」「状态栏与天气」。只点 GNOME 快捷设置中的深色开关时，Shell 主题不会同步，用 Aurora 入口或右键「切换深浅色」可重新统一外观。
  - 第一次升级后，保存工作并正常注销再登录一次，让 Wayland 会话发现新的天气、窗口预览和锁屏扩展。无需重启 GDM。
- 手动选取的图片按原路径引用，请保留文件。如果系统设置更改了两种模式的壁纸，Aurora 不会擅自覆盖。可在窗口右上角菜单中恢复上次组合。

**请保留项目目录的当前位置。** 当前主题、光标、壁纸和应用入口均引用这里的文件。移动或删除项目之前，请先还原桌面。

## 顶栏与天气

状态栏保持原生布局，高度为 28 个逻辑像素。默认浅色不透明度 20%，深色 30%。在状态栏页编辑两组数值和 Ubuntu 标志开关后点「应用状态栏样式」。原生概览按钮仍可点击或滚动。默认使用蓝色强调色，灰色对应 GNOME 的 slate。

点击天气图标或打开「状态栏」页，输入至少两个字符，再从搜索结果中选城市。系统定位保持原状。[Open-Meteo 城市搜索](https://open-meteo.com/en/docs/geocoding-api)会收到查询文字，[预报接口](https://open-meteo.com/en/docs)会收到所选城市的经纬度。天气数据由 Open-Meteo 提供，城市数据源为 GeoNames。用户会话每 30 分钟按需启动一次短时请求，锁屏时取消。断网会显示同一城市的缓存和本地更新时间，恢复联网后刷新。清除城市会同时清除缓存和停止查询。

## 登录和锁屏

日常锁屏沿用 GNOME 的当前壁纸与原生模糊。可单独关闭「锁屏与登录」中的锁屏样式。锁屏扩展只提供 CSS，未接入认证流程。

开机和注销后的 GDM 需要在 Ubuntu 本机的「锁屏与登录」页点击「安装」并完成系统授权。若终端提示 `pkexec must be setuid root`，请从正常登录的 Ubuntu 应用菜单启动外观设置。请勿修改系统程序的权限。安装前会重新从本机 Yaru 资源构建并校验，固定背景为《魔女宅急便》琪琪夜飞的预模糊版本。系统设置会影响所有用户，下次进入 GDM 时生效。

GDM 安装只接受当前指向 Yaru 的配置。管理员备份在 `/var/lib/aurora-desktop/`，包括原始资源、alternatives 列表与选择模式。新资源独立存放在 `/usr/local/share/aurora-desktop/gdm-theme.gresource`。可在同一页点「恢复」，或独立运行 `./aurora gdm-restore`，保留原 Yaru 文件和 PAM。个人桌面回退不会更改整机登录主题。系统升级 GNOME 主版本前建议先恢复登录主题。

## Dock 与外观

「Dock」页可以分别开关窗口缩略图和透视，调整下列数值后点「应用 Dock 设置」。恢复默认值会立即保存。保留 Ubuntu Dock 原有点击、右键菜单和拖动逻辑。

| 交互 | 默认值 |
| --- | --- |
| 悬停运行中的应用图标 | 250 毫秒后居中显示一排缩略图 |
| 卡片过渡 | 150 毫秒淡入并轻微上浮 |
| 悬停缩略图 | 400 毫秒后在原窗口位置显示完整画面 |
| 其他窗口可见度 | 15% |

预览期间，GNOME Shell 以合成器窗口副本和壁纸覆盖层实现透视。移开鼠标时移除覆盖层，点击缩略图才激活窗口。全屏、锁屏和概览时停用。扩展依赖 GNOME 50 和 Ubuntu Dock 105 的接口，无需 Dash to Panel 或独立后台服务。可在应用内关闭预览，或通过扩展管理器停用「Aurora · Dock 窗口预览」。

- Dock 位于底部中央，图标最大 44 像素。向屏幕底边轻推可唤出，移开后等待 200 毫秒，再滑动 200 毫秒收起。空桌面、普通窗口、最大化使用同一规则。
- 全屏时禁用底边唤出。按 Super 进入概览仍能看到 Dock。关闭紧急提醒与快捷键临时弹出 Dock 的行为，保留通知与原有收藏顺序。
- 半透明顶栏和 Dock 使用 WhiteSur 静态样式、细描边与原生动画。保留系统监控、剪贴板和风扇工具。没有加载实时模糊或另一套 Dock。
- GTK 3 和 Shell 延用 WhiteSur。GTK 4 / libadwaita 应用在 `~/.config/gtk-4.0/gtk.css` 中通过两条独立可撤销的 Aurora 导入管理：一是全局 `windowcontrols` 红绿黄圆点按钮（右上角、失焦变灰，可在「外观 → 窗口与 Dock」中随时开关，覆盖文件、设置、终端 Ptyxis、计算器等 GTK 4 应用，重新打开应用生效）；二是 Glassy 文件管理器样式（所有规则限定在 `window.nautilus-window` 下，在「文件管理器」页独立开关）。关闭对应开关即移除对应导入，保留其他规则。Chrome、Edge、Firefox、VS Code 等第三方应用保留自身界面。
- WhiteSur Alt 作为应用图标（浅色模式使用 `Aurora-WhiteSur` 以保持顶栏托盘如 fcitx5 `拼` 图标为清晰白色，深色模式使用 `Aurora-WhiteSur-dark`）。微信、Zotero、Ubuntu 应用中心使用用户级启动器，保留原命令和桌面文件名。ChatGPT 和 Antigravity 在主题内使用对应图标别名。未命中的应用（如阿伟云）沿用自己的图标。
- Bibata Modern Ice 采用 24 像素，兼容 XDG 图标目录和传统的 ~/.icons 搜索路径。部分常驻应用可能需要完全退出后重新打开。

## 命令与恢复

在终端进入项目文件夹，使用普通桌面用户运行，无需 sudo。

```bash
cd ~/UI/Aurora-Desktop
./aurora status
./aurora settings
./aurora weather
./aurora dock
./aurora accent blue  # blue purple pink red orange yellow green grey
./aurora toggle
./aurora light
./aurora dark
./aurora wallpapers
./aurora wallpaper "$HOME/UI/Aurora-Desktop/wallpapers/totoro041.jpg"
./aurora restore-pair
```

以下操作按需单独运行。

```bash
cd ~/UI/Aurora-Desktop
./aurora gdm-install  # 安装整机登录主题，需要管理员授权
./aurora gdm-restore  # 只恢复整机登录主题
./aurora restore      # 回到首次安装前的原始 Ubuntu 桌面
./aurora apply        # 重新应用 Aurora
```

首次应用前会保存设置的原始用户值、启动器及符号链接信息。备份位于 ~/.local/state/aurora-desktop/ 下按时间命名的目录。恢复会撤回本项目创建的链接和启动器，重建 Zotero 原来的符号链接，保留后来人工编辑过的文件。恢复前会再次保存当前配置。恢复后可用 `./aurora apply` 重新应用。

软件更新后，如果微信、Zotero 或应用中心的启动命令有变化，运行 `./aurora refresh-icons` 从原始文件重新生成用户副本。遇到手动修改过的用户副本时会停止。Ubuntu 应用中心原有的 SoftwareManagement 分类会触发 desktop-file-validate 提示，项目不更改其分类。

## 项目维护

| 文件 | 用途 |
| --- | --- |
| aurora、desktop.py | 命令入口、GNOME 设置、用户文件、备份和还原 |
| picker.py、settings_ui.py | GTK 4 和 libadwaita 外观设置及壁纸选择器 |
| themes.py、styles/、upgrade.py | 两套深浅样式、八种强调色、配置和回退 |
| extensions/、weather.py | 窗口预览、天气和锁屏扩展、城市搜索与预报缓存 |
| gdm.py、gdm_admin.py、login-background.c | 本机登录资源构建、独立授权和恢复 |
| shell.css、build.py | 顶栏和 Dock 细节、颜色、图标与主题构建 |
| gallery.py、wallpapers/ | 壁纸目录、官方地址、下载补齐与尺寸校验 |
| assets/、build/ | 本机保留的上游素材和生成的主题，全部在项目目录内 |

修改 shell.css 或 build.py 后，运行 `/usr/bin/python3 build.py`，再在外观设置中重新应用状态栏样式。重建 16 个 GTK 3 变体使用项目内置的 `assets/gtk-src/`、sassc 和 `/usr/bin/python3 themes.py`（无需外部同级源码仓库）。登录资源构建使用 cc、pkg-config、GdkPixbuf 和 glib-compile-resources。运行 `/usr/bin/python3 gallery.py` 只会补齐缺少或损坏的官方壁纸。Git 忽略已下载素材、构建产物和缓存。迁移时应保留整个目录，本机路径及启动器需要重新核对。

### 检查

在本机已登录的桌面会话中运行以下命令。安装与回滚测试使用临时文件和内存设置，预览测试会短暂打开独立窗口。会话和光标检查读取真实设置。Dock 测试调用本机扩展的显示逻辑，模拟鼠标和全屏状态，未向桌面发送按键或鼠标事件。

```bash
/usr/bin/python3 -c 'import gdm; gdm.prepare()'
/usr/bin/python3 -m unittest discover -s tests -v
/usr/bin/python3 tests/center.py
/usr/bin/python3 tests/shell.py --preview
/usr/bin/python3 tests/preview.py
/usr/bin/python3 tests/session.py
/usr/bin/python3 tests/cursor.py
/usr/bin/python3 tests/restore_drill.py
gjs tests/dock.js
```

真实体验还需留意全屏视频或游戏中触底是否始终隐藏、分数缩放下的文字和指针，以及重新登录后的显示。请勿为了应用本项目强制重启 Wayland 会话。

## 素材来源

- [WhiteSur GTK](https://github.com/vinceliuice/WhiteSur-gtk-theme/tree/d5782652) 使用此前安装的 Light 和 Dark 主题。原文件拷贝在 assets/base/，上游仓库未修改。
- [WhiteSur Icon Theme](https://github.com/vinceliuice/WhiteSur-icon-theme/tree/73d8040da51a9ed74e47c7366e7e9ff437601a5c) 使用 --alternative 构建，独立名称为 Aurora-WhiteSur。
- [linux-desktop-theme](https://github.com/VirgoLeo1/linux-desktop-theme) 提供光标选择参考。[Bibata Modern Ice](https://github.com/ful1e5/Bibata_Cursor) 来自本机已有备份，index.theme 标注 v2.0.6。
- [吉卜力官方图集](https://www.ghibli.jp/works/) 的横屏剧照均为 1920 × 1038。内屏为 2560 × 1440，使用 GNOME 居中铺满，左右各裁去约 2%。图片版权归各自权利人。链接为官方原图。

| 浅色推荐 | 深色推荐 |
| --- | --- |
| [《千与千寻》晚霞与海上列车](https://www.ghibli.jp/gallery/chihiro043.jpg) | [《魔女宅急便》琪琪夜飞](https://www.ghibli.jp/gallery/majo011.jpg) |
| [《龙猫》田野与积云](https://www.ghibli.jp/gallery/totoro041.jpg) | [《龙猫》雨夜等车](https://www.ghibli.jp/gallery/totoro029.jpg) |
| [《哈尔的移动城堡》云中城堡](https://www.ghibli.jp/gallery/howl049.jpg) | [《哈尔的移动城堡》暮色中的移动城堡](https://www.ghibli.jp/gallery/howl011.jpg) |
| [《龙猫》夏日乡间小屋](https://www.ghibli.jp/gallery/totoro001.jpg) | [《千与千寻》夜幕中的汤屋](https://www.ghibli.jp/gallery/chihiro011.jpg) |
| [《魔女宅急便》海边草坡](https://www.ghibli.jp/gallery/majo038.jpg) | [《千与千寻》水中铁轨与无脸男](https://www.ghibli.jp/gallery/chihiro041.jpg) |
