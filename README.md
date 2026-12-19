# Aurora Desktop

适用于这台 Ubuntu 26.04.1、GNOME Shell 50.1、Wayland 笔记本。Aurora 通过本机的 User Themes 和 Ubuntu Dock 105 应用外观，命令执行完成后退出。壁纸窗口关闭后不保留后台进程。

## 日常使用

按 Super 键，搜索 **Aurora**。

- **Aurora · 一键切换外观** 会同步更换顶栏、Dock、GTK 3 主题、图标配色、系统深浅色偏好和对应壁纸。只点 GNOME 快捷设置中的深色开关时，Shell 主题不会同步。用 Aurora 入口可以重新统一外观。
- **Aurora · 选择壁纸** 提供 10 张吉卜力剧照和本地图片选择。点击图片立即应用，只改当前模式。窗口左上角可切换外观，右上角菜单可恢复上次配对的两张图，或还原安装前的桌面。
- 手动选取的图片按原路径引用，请保留文件。如果系统设置更改了两种模式的壁纸，Aurora 不会擅自覆盖。可在选择器菜单中恢复上次组合。

**请保留项目目录的当前位置。** 当前主题、光标、壁纸和两个入口均引用这里的文件。移动或删除项目之前，请先还原桌面。

## Dock 与外观

- Dock 位于底部中央，图标最大 44 像素。向屏幕底边轻推可唤出，移开后等待 200 毫秒，再滑动 200 毫秒收起。空桌面、普通窗口、最大化使用同一规则。
- 全屏时禁用底边唤出。按 Super 进入概览仍能看到 Dock。关闭紧急提醒与快捷键临时弹出 Dock 的行为，保留通知与原有收藏顺序。
- 半透明顶栏和 Dock 使用 WhiteSur 静态样式、细描边与原生动画。保留系统监控、剪贴板和风扇工具。没有加载实时模糊或另一套 Dock。
- 两套主题均从 WhiteSur 的 Shell 和 GTK 2/3 文件构建。未写入全局 GTK 4 样式，libadwaita 原生控件按各应用的配色支持显示。
- WhiteSur Alt 作为应用图标。微信、Zotero、Ubuntu 应用中心使用用户级启动器，保留原命令和桌面文件名。ChatGPT 和 Antigravity 在主题内使用对应图标别名。未命中的应用（如阿伟云）沿用自己的图标。
- Bibata Modern Ice 采用 24 像素，兼容 XDG 图标目录和传统的 ~/.icons 搜索路径。部分常驻应用可能需要完全退出后重新打开。

## 命令与恢复

在终端进入项目文件夹，使用普通桌面用户运行，无需 sudo。

```bash
cd ~/UI/Aurora-Desktop
./aurora status
./aurora toggle
./aurora light
./aurora dark
./aurora wallpapers
./aurora wallpaper "$HOME/UI/Aurora-Desktop/wallpapers/totoro041.jpg"
./aurora restore-pair
```

**恢复原桌面** 可在壁纸窗口右上角菜单操作，或使用以下命令。

```bash
cd ~/UI/Aurora-Desktop
./aurora restore
```

首次应用前会保存设置的原始用户值、启动器及符号链接信息。备份位于 ~/.local/state/aurora-desktop/ 下按时间命名的目录。恢复会撤回本项目创建的链接和启动器，重建 Zotero 原来的符号链接，保留后来人工编辑过的文件。恢复前会再次保存当前配置。恢复后可用 `./aurora apply` 重新应用。

软件更新后，如果微信、Zotero 或应用中心的启动命令有变化，运行 `./aurora refresh-icons` 从原始文件重新生成用户副本。遇到手动修改过的用户副本时会停止。Ubuntu 应用中心原有的 SoftwareManagement 分类会触发 desktop-file-validate 提示，项目不更改其分类。

## 项目维护

| 文件 | 用途 |
| --- | --- |
| aurora、desktop.py | 命令入口、GNOME 设置、用户文件、备份和还原 |
| picker.py | GTK 4 和 libadwaita 壁纸选择器 |
| shell.css、build.py | 顶栏和 Dock 细节、颜色、图标与主题构建 |
| gallery.py、wallpapers/ | 壁纸目录、官方地址、下载补齐与尺寸校验 |
| assets/、build/ | 本机保留的上游素材和生成的主题，全部在项目目录内 |

修改 shell.css 或 build.py 后，运行 `/usr/bin/python3 build.py`，再切换两次外观加载更新。运行 `/usr/bin/python3 gallery.py` 只会补齐缺少或损坏的官方壁纸。Git 忽略已下载素材、构建产物和缓存。迁移时应保留整个目录，本机路径及启动器需要重新核对。

### 检查

在本机已登录的桌面会话中运行以下命令。安装与回滚测试使用临时文件和内存设置，预览测试会短暂打开独立窗口。会话和光标检查读取真实设置。Dock 测试调用本机扩展的显示逻辑，模拟鼠标和全屏状态，未向桌面发送按键或鼠标事件。

```bash
/usr/bin/python3 -m unittest discover -s tests -v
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
