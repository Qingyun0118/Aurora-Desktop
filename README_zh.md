# Aurora Desktop

> 基于 WhiteSur 视觉风格的轻量化跨平台桌面方案，现已同时支持 **Ubuntu GNOME** 与 **Windows 11 原生版**：半透明顶栏与天气组件、自动隐藏悬浮 Dock + 窗口悬停预览/透视、WhiteSur Alt 图标、深浅色联动壁纸，以及经过端到端验证的一键回退还原。

[![Ubuntu](https://img.shields.io/badge/Ubuntu-26.04%20LTS-E95420?logo=ubuntu&logoColor=white)](#环境要求ubuntu-gnome)
[![GNOME](https://img.shields.io/badge/GNOME%20Shell-50%20%2F%20Wayland-4A86CF?logo=gnome&logoColor=white)](#环境要求ubuntu-gnome)
[![Windows 11](https://img.shields.io/badge/Windows%2011-原生%20C%2B%2B%20x64-0078D6?logo=windows11&logoColor=white)](#windows-11-轻量化原生版)
[![License](https://img.shields.io/badge/License-GPL--3.0-blue.svg)](LICENSE)

[English](README.md) | **简体中文**

[**下载 Windows 11 x64 便携版 v1.2.3**](https://github.com/Qingyun0118/Aurora-Desktop/releases/download/v1.2.3/Aurora-Desktop-Windows-x64-v1.2.3.zip) · [更新说明](https://github.com/Qingyun0118/Aurora-Desktop/releases/tag/v1.2.3) · [Windows 使用指南](windows/README.md)

![Aurora Desktop 浅色桌面总览](docs/screenshots/light-desktop.png)

---

## 核心特性

- **WhiteSur 半透明顶栏与轻量天气**：28px 精简顶栏，支持浅色/深色背景不透明度独立调节、左侧 Ubuntu 圆形 Logo、零拖尾下拉菜单，以及基于 **Open-Meteo** 的手动选城天气组件（不开启系统定位、断网显示缓存、锁屏暂停刷新）。
- **悬浮自动隐藏 Dock + 窗口悬停预览与透视**：直接复用系统原生 **Ubuntu Dock**（不装第二套 Dock、零独立后台常驻进程）。鼠标移开自动收起，全屏时彻底禁用底边唤出；悬停运行中的应用图标弹出多窗口缩略图，悬停缩略图进入**窗口透视（Peek Mode）**，预览期间不抢占窗口焦点。
- **全局统一红绿黄窗口按钮 & Glassy 文件管理器**：通过独立可撤销的 GTK 4 样式规则，将右上角 🟡最小化 · 🟢最大化 · 🔴关闭圆点（含后台失焦变灰）统一覆盖到 **GTK 3** 与全部 **GTK 4 / libadwaita** 应用（文件、设置、Ptyxis 终端、计算器、日历等）；同时提供仅作用于 Nautilus 的 **Glassy** 玻璃渐变开关。
- **8 种强调色 & 深浅色一键联动**：同步切换 Shell 顶栏、GTK 3 强调色变体、系统强调色、图标主题（浅色模式使用 `Aurora-WhiteSur` 保持顶栏如 `fcitx5` 托盘图标为清晰白色，深色模式使用 `Aurora-WhiteSur-dark`）与配对壁纸。
- **WhiteSur Alt 图标 & Bibata Modern Ice 光标**：采用 WhiteSur Alt 圆角图标（自动检测并适配本机已安装的微信、Zotero、Ubuntu 应用中心，未安装自动跳过）及 24px `Bibata-Modern-Ice` 光标。
- **日常锁屏 & 可选 GDM 开机登录主题**：通过独立 `unlock-dialog` 扩展美化 `Super+L` 日常锁屏；开机登录界面（GDM）通过系统 `update-alternatives` 独立注册与切换，不改 PAM、不覆盖原 Yaru 文件。
- **可靠的一键回退机制**：首次安装前完整记录所有被修改的 GSettings 用户值、文件、符号链接、启动器、扩展与 GTK 4 配置。任何时候不想继续使用，一条 `./aurora restore` 或 `./aurora restore --all` 即可完整还原回安装前的原始 Ubuntu 桌面。

---

## 效果展示

<table>
  <tr>
    <td width="50%">
      <img src="docs/screenshots/light-desktop.png" alt="浅色桌面与 Glassy 文件管理器" />
      <br /><sub><b>浅色桌面</b> · 半透明顶栏、Ubuntu Logo、天气组件与 Glassy 文件管理器（统一 GTK 4 红绿黄圆点）</sub>
    </td>
    <td width="50%">
      <img src="docs/screenshots/dark-center.png" alt="深色模式与统一外观控制中心" />
      <br /><sub><b>深色模式与控制中心</b> · 单一 Aurora 入口集中管理外观、8 种强调色与窗口按钮开关</sub>
    </td>
  </tr>
  <tr>
    <td width="50%">
      <img src="docs/screenshots/wallpapers.png" alt="深浅色联动壁纸库" />
      <br /><sub><b>深浅色壁纸选择页</b> · 10 张吉卜力官方剧照 + 本地选图，浅色与深色各自独立记忆</sub>
    </td>
    <td width="50%">
      <img src="docs/screenshots/dock-previews.png" alt="Dock 悬停多窗口预览" />
      <br /><sub><b>Dock 悬停窗口预览</b> · 悬浮 Dock 缩略图预览，同时展示前景彩色 / 后台失焦变灰按钮对比</sub>
    </td>
  </tr>
  <tr>
    <td width="50%">
      <img src="docs/screenshots/dock-peek.png" alt="Dock 窗口透视模式" />
      <br /><sub><b>Dock 窗口透视（Peek）</b> · 指针停留在缩略图上完整透视目标窗口，移开即刻恢复</sub>
    </td>
    <td width="50%">
      <img src="docs/screenshots/lock-login.png" alt="锁屏与 GDM 登录界面" />
      <br /><sub><b>日常锁屏与可选 GDM 登录</b> · 居中轻字重时钟、圆形头像与半透明圆角密码框</sub>
    </td>
  </tr>
</table>

---

## Windows 11 轻量化原生版

[下载 v1.2.3 便携 ZIP（7.90 MiB）](https://github.com/Qingyun0118/Aurora-Desktop/releases/download/v1.2.3/Aurora-Desktop-Windows-x64-v1.2.3.zip)。升级前先退出旧版。将整个压缩包解压到长期保留的目录，运行 `Aurora.exe` 即可预览，确认后点击「启用 Aurora 桌面」。原有固定应用和自定义延迟会保留。

<table>
  <tr>
    <td width="50%">
      <img src="docs/screenshots/win-light.png" alt="Windows 11 浅色桌面" />
      <br /><sub><b>Windows 11 · 浅色桌面</b> · 半透明顶栏（Windows 11 Logo、矢量雪花天气、macOS 顺序彩色电量百分比与充电闪电）与 WhiteSur Alt 悬浮 Dock</sub>
    </td>
    <td width="50%">
      <img src="docs/screenshots/win-dark.png" alt="Windows 11 深色模式与控制中心" />
      <br /><sub><b>Windows 11 · 深色模式与控制中心</b> · 6 页统一外观设置、8 种强调色、低电量黄色提示与非空满载回收站图标</sub>
    </td>
  </tr>
  <tr>
    <td width="50%">
      <img src="docs/screenshots/win-wallpapers.png" alt="Windows 11 深浅色壁纸库" />
      <br /><sub><b>深浅色联动壁纸库</b> · 10 张吉卜力剧照 + 本地选图，浅色与深色模式独立记忆并联动模糊锁屏</sub>
    </td>
    <td width="50%">
      <img src="docs/screenshots/win-settings.png" alt="Windows 11 状态栏与天气设置" />
      <br /><sub><b>状态栏与天气设置</b> · 浅/深色顶栏不透明度独立调节，基于 Open-Meteo 手动选城且不请求定位</sub>
    </td>
  </tr>
  <tr>
    <td width="50%">
      <img src="docs/screenshots/win-dock.png" alt="Dock 悬停速度与精细调节" />
      <br /><sub><b>Dock</b> · 选择快速、标准或舒缓，也可分别微调预览和透视延迟。</sub>
    </td>
    <td width="50%">
      <img src="docs/screenshots/win-appearance.png" alt="外观与开机自启动选项" />
      <br /><sub><b>外观</b> · 设置强调色、指针和登录时自动启用桌面的偏好。</sub>
    </td>
  </tr>
</table>

### Windows v1.2.3 更新

<table>
  <tr>
    <td width="50%">
      <img src="docs/screenshots/v1.2.2-fig1.png" alt="Windows 11 v1.2.2 顶栏托盘直达、输入法状态与悬浮 Dock 预览" />
      <br /><sub><b>v1.2.2 · 顶栏直达、输入法与悬浮 Dock</b> · 顶栏左侧直接操作后台托盘应用、右侧实时显示输入法状态（<code>中拼</code>），配合悬浮 Dock 窗口缩略图预览与九宫格桌面抽屉</sub>
    </td>
    <td width="50%">
      <img src="docs/screenshots/v1.2.2-fig2.png" alt="Windows 11 v1.2.2 桌面虚拟分区收纳" />
      <br /><sub><b>v1.2.2 · 桌面虚拟分区收纳</b> · 自定义毛玻璃分区整理桌面项目（不移动真实文件路径），双击桌面空白处一键收起或恢复</sub>
    </td>
  </tr>
</table>

- **顶栏与后台应用直达**　在顶栏左侧直接单击、双击或右键操作兼容的后台应用（不弹出底部 Windows 任务栏），右侧实时查看当前输入法和中英文状态（如 `中拼`）。左键点击输入法标识切换键盘布局，右键打开语言设置；高权限或特殊系统托盘项仍可通过「⌃」访问原生托盘。
- **桌面分区收纳**　在设置中开启「分区收纳」，自由新建和拖动分区整理快捷方式与文件，原文件路径保持不变；双击桌面空白处可一键收起或恢复全部图标与分区。
- **桌面抽屉**　点击 Dock 九宫格，支持按名称、拼音全拼或首字母搜索桌面项目，桌面图标隐藏时也能随时唤出。
- **图标与内存优化**　Windows 和 Linux 共用全新极光 A 应用图标；Windows 版优化 Dock 绘制与闲置图标缓存释放，修复「待整理」分区偶尔消失的问题。
- **v1.2.2.1 问题修复**　通过 Explorer Shell COM 启动应用，修复从 Aurora 启动的应用（如微信、阿伟云）最小化到托盘后在任务管理器中归并到 `Aurora Desktop` 下的问题；修复 `TaskbarCreated` 广播自激循环与高权限窗口（如任务管理器）导致的桌面原图标/收纳分区来回闪烁问题；增加托盘代理 Z-order 自动恢复机制。
- **v1.2.3 问题修复**　修复托盘代理拦截 `SHAppBarMessage` 共享内存导致主屏顶栏工作区未预留的问题，并将第三方 AppBar 消息完整重封送给 Explorer；修复窗口最大化后被误判为全屏导致顶部状态栏过一会消失且缩小后需点空白桌面才恢复的问题；新增主屏普通窗口顶栏避让逻辑，修复部分应用（如截图工具）打开时顶部进入状态栏下方导致按钮无法点击的问题。

### Dock 与开机自启动

- **分步预览**　触碰主屏幕底边中部只唤出 Dock。悬停运行中的应用图标后显示窗口缩略图，移到缩略图上才进入 Peek 透视。预览模式下，触发位置在 Windows 任务栏上方。
- **三档悬停速度**　快速、标准、舒缓的预览和透视延迟分别为 150/250、250/400、450/650 毫秒。默认使用标准档，两项延迟都能按 50 毫秒微调。
- **从桌面拖入**　把一个 `.exe` 或指向应用的 `.lnk` 拖到屏幕底边，等 Dock 出现后对准插入线松开。相同程序和参数的入口会移动到新位置，启动参数不同的快捷方式可分别保留。
- **拖动排序**　文件资源管理器和其他应用都能拖动排序。将运行中的应用拖入固定区会自动固定。向上拖到出现「移除」后松手即可取消固定。分隔线右侧的系统工具可单独排序。
- **开机自启动**　「外观」里的开关默认开启，首次成功启用桌面后才注册。正常退出会保留下次登录自启动。关闭开关、返回预览或一键还原可停止自启动。

### Windows 运行与恢复

Aurora 使用原生 C++17、Win32、Direct2D 和 DWM。半透明顶栏提供时钟、天气、电量和系统托盘入口。天气与锁屏由辅助程序按需处理。

按 `Ctrl + Alt + F11` 打开设置，按 `Ctrl + Alt + F12` 退出并恢复任务栏。需要还原壁纸与锁屏时，运行 `Restore.cmd`。详见 [Windows 使用、恢复与构建指南](windows/README.md)。

---

## 环境要求（Ubuntu GNOME）

- **实测系统**：Ubuntu 26.04 LTS · GNOME Shell 50 · Wayland · Ubuntu Dock（`ubuntu-dock@ubuntu.com`）
- **基础系统依赖**：
  ```bash
  sudo apt update && sudo apt install -y \
    git curl sassc python3-gi gir1.2-gtk-4.0 gir1.2-adw-1 gnome-shell-extensions
  ```
- **可选依赖（仅当你需要构建并启用开机 GDM 登录界面主题时安装）**：
  ```bash
  sudo apt install -y gcc pkg-config libgdk-pixbuf-2.0-dev libglib2.0-dev-bin
  ```

---

## 快速安装

> 请使用当前桌面普通用户运行，**不要**使用 `sudo`。

```bash
git clone https://github.com/<你的用户名>/Aurora-Desktop.git
cd Aurora-Desktop
./install.sh
```

`./install.sh` 会自动完成以下步骤：
1. 检查系统依赖（`git`、`curl`、`sassc`、GTK 4 / Adwaita 绑定及 `User Themes` 扩展）。
2. 自动从官方上游源拉取所需素材到项目本地 `assets/`（WhiteSur GTK、WhiteSur Icon、Bibata Modern Ice 光标），并从吉卜力官网下载 10 张剧照到 `wallpapers/`。
3. 在项目本地 `build/` 中构建独立的 Aurora 主题、16 组强调色 GTK 3 变体与 WhiteSur Alt 图标（不污染系统目录）。
4. 备份你当前的原始 Ubuntu 桌面配置与文件到 `~/.local/state/aurora-desktop/`，随后应用 Aurora Desktop。*(若首次安装中途发生任何错误，将自动原子回滚，不残留半成品状态。)*

如果你希望先完成下载和构建、稍后再手动应用：
```bash
./install.sh --setup-only   # 仅拉取素材与构建，不改动当前桌面
./aurora apply              # 确认后应用到当前桌面
```

### 安装后的三步上手
1. **保存工作并注销重新登录一次**：让 Wayland 会话发现并加载 3 个新扩展（`aurora-weather`、`aurora-lock`、`aurora-previews`）。
2. 按 **`Super`** 键搜索 **`Aurora`**，打开 7 页统一控制中心：
   - **点击图标**：进入统一外观设置；
   - **右键图标**：快捷执行「切换深浅色」「选择壁纸」「Dock 与窗口预览」「状态栏与天气」。
3. **（可选）安装开机登录主题（GDM）**：在控制中心「锁屏与登录」页点击「安装」完成系统授权，或运行：
   ```bash
   ./aurora gdm-install
   ```

> **使用期间请勿移动或删除 `Aurora-Desktop` 目录**：当前主题、图标、光标与启动器均以符号链接指向这里。如需移动或删除目录，请先执行回退还原。

---

## 日常使用

### 统一控制中心
按 `Super` 搜索 **`Aurora`** 或在终端运行 `./aurora settings`：

| 设置页面 | 主要功能 |
| --- | --- |
| **外观** | 浅色/深色模式一键切换、8 种强调色、全局 GTK 4 窗口控制按钮开关 |
| **状态栏** | Open-Meteo 天气城市搜索（无系统定位）、Ubuntu Logo 开关、浅色/深色顶栏不透明度 |
| **Dock** | 悬停窗口缩略图开关、延迟与动画时长、窗口透视开关、透视延迟与其他窗口不透明度 |
| **文件管理器** | Glassy 玻璃渐变质感独立开关（仅作用于 Nautilus 主窗口） |
| **壁纸** | 10 张吉卜力浅/深推荐剧照 + 本地图片选择（深浅色各自独立记忆） |
| **锁屏与登录** | 日常锁屏样式开关（`Super+L`）+ 系统级 GDM 登录主题安装/恢复 |
| **备份与恢复** | 一键还原至安装前的原始 Ubuntu 桌面 + 备份位置查看 |

### 常用命令行

```bash
./aurora settings               # 打开统一外观控制中心
./aurora toggle                 # 一键切换浅色 / 深色（同步顶栏、GTK、图标与壁纸）
./aurora light                  # 切换为浅色模式
./aurora dark                   # 切换为深色模式
./aurora accent blue            # 切换强调色：blue purple pink red orange yellow green grey
./aurora wallpapers             # 直接打开壁纸页
./aurora wallpaper /图片路径.jpg # 为当前模式设置自定义本地壁纸
./aurora restore-pair           # 恢复上次记住的深浅色壁纸组合
./aurora dock                   # 直接打开 Dock 与窗口预览页
./aurora weather                # 直接打开状态栏与天气页
./aurora status                 # 检查配置、符号链接、GTK 4 导入、扩展与 GDM 状态
./aurora refresh-icons          # 软件更新后刷新已适配应用的启动器图标
./aurora gdm-install            # （可选）安装 Aurora 开机登录主题（需管理员授权）
./aurora gdm-restore            # 单独还原系统默认 Yaru 登录主题
```

---

## 回退与卸载（完整还原至原始 Ubuntu 桌面）

如果你不想继续使用 Aurora，可以随时无损回退到安装前的原始 Ubuntu 桌面。

### 方式一：图形界面一键还原
打开 **`Aurora` → `备份与恢复` → `还原…`** 并确认。
*(如果此前还安装过系统级 GDM 登录主题，确认弹窗会自动提醒你，可同步在「锁屏与登录」页点「恢复」或运行 `./aurora gdm-restore`。)*

### 方式二：命令行一键还原

```bash
cd Aurora-Desktop

# 还原个人桌面（顶栏、Dock、主题、图标、光标、壁纸、GTK 4 样式、扩展与启动器）
# 若检测到系统 GDM 仍为 Aurora，会自动打印醒目提示
./aurora restore

# 一条命令彻底还原个人桌面 + 系统级 GDM 登录界面：
./aurora restore --all
```

### 回退正确性保障
| 还原范围 | 具体保障机制 |
| --- | --- |
| **GNOME 系统设置** | 逐项恢复 `interface`、`background`、`dash-to-dock`、`wm.preferences`、`user-theme`、`shell` 的安装前原始用户值；原本未自定义的键精确 `reset` 回默认值。 |
| **GNOME 扩展** | 先从启用列表移除 Aurora 三个扩展，**等待 GNOME Shell 完全卸载扩展样式表后再删除磁盘文件**（避免实时会话触发 `User Themes` 报错），同时**保留你在安装 Aurora 之后自行安装的其他扩展**。 |
| **GTK 4 用户样式** | 仅移除 `~/.config/gtk-4.0/gtk.css` 中带 Aurora 标记的两条 `@import`，完整保留你原有及后续新增的自定义 CSS；若原文件本就不存在且清理后为空则删除文件。 |
| **文件、链接与缓存** | 撤回项目创建的全部主题/图标/光标符号链接、单一 `Aurora` 启动器及空的天气缓存目录；恢复原有符号链接，且**绝不覆盖你后来手动修改过的文件**。 |
| **系统级 GDM** | `./aurora gdm-restore` 或 `./aurora restore --all` 按原 `update-alternatives` 模式（`auto`/`manual`）完整切回系统 Yaru 资源并清理 `/usr/local/share/aurora-desktop/gdm-theme.gresource`。 |
| **恢复前二次快照** | 执行还原前会在 `~/.local/state/aurora-desktop/` 自动保存一份还原前快照，以后随时可再次运行 `./aurora apply` 重新启用。 |

还原完成后建议**注销并重新登录一次**，使桌面会话彻底切回原始状态；确认无误后即可直接删除 `Aurora-Desktop` 目录（以及可选删除 `~/.local/state/aurora-desktop/`）。

---

## 自动化测试与回退演练

所有测试均在隔离临时目录与内存 / `keyfile` GSettings 后端下运行，不会改动你当前的真实桌面配置：

```bash
/usr/bin/python3 -m unittest discover -s tests -v  # 单元测试（含「全新模拟 Ubuntu → 安装 → 改动所有设置 → 完整回退」端到端闭环测试）
/usr/bin/python3 tests/restore_drill.py            # 在隔离环境中重放本机真实 v1+v2 安装记录并验证完整回退
/usr/bin/python3 tests/center.py                   # 校验控制中心全部 7 个页面与 GTK 4 CSS 零语法错误
/usr/bin/python3 tests/shell.py                    # 无头 Wayland GNOME Shell 50 端到端集成测试
/usr/bin/python3 tests/session.py                  # 当前已登录会话只读核对
/usr/bin/python3 tests/cursor.py                   # Xcursor 光标解析核对
gjs tests/dock.js                                  # Ubuntu Dock 自动隐藏与全屏防误触测试
```

---

## 致谢、版权与协议

- **开源协议**：本项目遵循 [GNU General Public License v3.0](LICENSE)
- **上游开源项目**（在运行 `./install.sh` 时从官方源拉取至本地 `assets/`，不随本仓库直接分发）：
  - [WhiteSur GTK Theme](https://github.com/vinceliuice/WhiteSur-gtk-theme) — vinceliuice
  - [WhiteSur Icon Theme](https://github.com/vinceliuice/WhiteSur-icon-theme) — vinceliuice（`--alternative` 版本）
  - [Bibata Cursor](https://github.com/ful1e5/Bibata_Cursor) — ful1e5（`Bibata-Modern-Ice`）
  - 天气数据来源：[Open-Meteo](https://open-meteo.com/) 与 GeoNames
- **壁纸版权说明**：10 张可选壁纸均在安装准备阶段由用户直接从[吉卜力工作室官方图集](https://www.ghibli.jp/works/)拉取，**不随本 Git 仓库分发**，图片版权归各自权利人所有。
