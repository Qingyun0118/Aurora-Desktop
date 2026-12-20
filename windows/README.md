# Aurora Desktop v1.1 · Windows x64

轻量化 Windows 11 桌面主题与交互工具，复刻 Aurora Desktop 的半透明顶栏、悬浮 Dock、窗口预览/透视及深浅色主题联动，使用原生 C++ / Win32 / Direct2D / DirectComposition 与 DWM 缩略图实现，无 Electron 或浏览器内核依赖，并支持一键还原与异常退出保护。

---

## 核心特性

- **半透明顶栏**：28px 精简顶栏，支持浅色 / 深色不透明度独立调节、左侧 Windows 11 Logo 开始菜单入口、日期时间、Open-Meteo 手动选城天气（支持晴/多云/雨/雪/雾/雷雨矢量图标、不请求系统定位、断网保留缓存、锁屏暂停更新）、按需唤出原生系统托盘，以及网络 / 音量 / macOS 顺序彩色电量指示（左侧百分比 + 分级绿/黄/红电池与充电闪电）。
- **悬浮自动隐藏 Dock**：底边触发平滑弹出，全屏游戏或全屏应用期间自动禁用唤出；支持 WhiteSur Alt 图标集、运行中应用分组、右键固定/取消固定、滚轮翻页，以及固定入口（外观设置、支持空/满状态自动切换与右键清空的回收站、开始菜单）。
- **DWM 实时窗口预览与透视（Peek）**：悬停应用图标弹出多窗口实时缩略图，悬停缩略图可进入窗口透视模式（预览目标窗口且不抢占当前窗口焦点）。
- **深浅色联动与主题外观**：支持深浅色一键切换、8 种强调色、10 张内置吉卜力剧照及本地选图（深浅色独立记忆）、可选 Bibata Modern Ice 鼠标指针，以及预生成模糊锁屏背景自动切换（保留系统时钟、PIN 与 Windows Hello）。
- **轻量与安全边界**：专注桌面主题与交互，不替换系统资源管理器，不修改第三方应用界面；天气与锁屏同步交由按需启动的瞬态辅助程序 `AuroraHelper.exe` 完成，完成后即退出，不常驻后台。
- **一键还原与异常保护**：启用桌面时自动拉起恢复守护进程并记录原始任务栏状态；异常退出时自动恢复原生任务栏与指针，也可随时一键还原。

---

## 环境要求

- **操作系统**：Windows 11 x64（已在 Windows 11 26H2 x64 实测）
- **运行依赖**：无需额外安装运行库（`Aurora.exe` 静态链接；`AuroraHelper.exe` 仅使用 Windows 内置 .NET Framework 4 与 WinRT 接口）

---

## 快速上手

1. 升级时先从旧版菜单退出 Aurora。解压发布包 `Aurora-Desktop-Windows-x64-v1.1.zip` 到长期保留的本地目录（请保持 `Aurora.exe`、`AuroraHelper.exe` 与 `media/` 目录同级）。
2. 双击运行 `Aurora.exe`：
   - 默认以**预览模式**启动（不隐藏 Windows 原生任务栏），自动打开中文外观设置窗口并展示顶栏与 Dock。
   - 在设置窗口右下角点击 **「启用 Aurora 桌面」** 即可接管底部任务栏并应用深浅色壁纸、锁屏与指针联动。
3. **日常操作**：
   - 鼠标移至屏幕底部中间唤出 Dock；点击顶栏右侧向上箭头图标（`^`）可临时唤出 Windows 原生任务栏与系统托盘图标。
   - 右键点击顶栏或 Dock 空白/工具区可快速切换深浅色、打开设置、返回预览或退出。
   - 再次双击 `Aurora.exe` 会直接唤出已运行实例的设置窗口。

---

## Dock 操作

- **从底边到透视**　启用桌面后，触碰主屏幕底边中部只唤出 Dock。移到正在运行的应用图标上才显示缩略图，再悬停某张缩略图进入 Peek。预览模式保留 Windows 任务栏，触发位置在任务栏上方。
- **固定应用**　从桌面或资源管理器拖动一个 `.exe` 或指向应用的 `.lnk` 到触发位置。Dock 出现后，移到分隔线左侧，看准强调色插入线再松手。原文件留在原处，拖入不会启动应用。也可右键运行中的图标，或在「Dock」页点击「添加应用」。
- **多个启动入口**　同一程序和参数再次拖入时移动原图标。参数不同的快捷方式分别保存，保留工作目录。带参数的图标按对应参数启动程序，无法区分归属的窗口共享该程序的预览。
- **排列和取消固定**　拖动应用图标排序。临时运行的应用拖入固定区会自动固定。文件资源管理器与其他应用操作相同。将固定图标拖到 Dock 上沿约 80 个逻辑像素以外，出现「移除」后松手即可取消固定。运行中的窗口不会关闭。设置、回收站和开始菜单可在分隔线右侧排序。
- **悬停速度**　在「Dock」页切换下列预设。可按 50 毫秒微调，淡入时间独立设置。升级保留已有延迟和固定应用。

| 预设 | 图标到窗口预览 | 缩略图到 Peek |
| --- | ---: | ---: |
| 快速 | 150 ms | 250 ms |
| 标准（默认） | 250 ms | 400 ms |
| 舒缓 | 450 ms | 650 ms |

## 开机自启动

「外观」页的开关默认开启。首次成功启用桌面后，Aurora 才向当前用户的 Windows 登录启动项写入程序路径。只打开预览不会注册。下次登录自动启用桌面，不弹设置窗口。

正常退出保留下次登录启动。关闭开关、返回预览或一键还原会移除启动项。返回预览和一键还原会保留开关偏好，重新启用桌面时按偏好生效。移动程序目录后，请在新位置重新启用桌面以更新路径。

## 快捷键与命令行

| 入口 / 参数 | 作用 |
| --- | --- |
| `Ctrl + Alt + F11` | 打开 Aurora 外观设置窗口 |
| `Ctrl + Alt + F12` | 退出 Aurora（自动恢复原生任务栏、工作区与指针） |
| `Aurora.exe --apply` | 启动并直接启用 Aurora 桌面 |
| `Aurora.exe --quit` | 退出当前运行的 Aurora（保留已应用壁纸） |
| `Aurora.exe --restore` | 一键还原 Aurora 修改的任务栏、指针、壁纸与锁屏设置并退出 |
| 双击 `Restore.cmd` | 紧急恢复快捷脚本（等价于 `Aurora.exe --restore`） |

---

## 备份与恢复机制

- 配置、日志与系统备份保存在 `%LOCALAPPDATA%\AuroraDesktop`。
- **退出 Aurora**：立即恢复 Windows 原生任务栏、桌面工作区和系统鼠标指针，保留已应用的壁纸。
- **一键还原并退出**：除恢复任务栏与指针外，进一步将壁纸与锁屏背景还原至首次应用前的原始文件；若检测到你在外部手动更换了壁纸或锁屏，则会尊重你的新设置，不会覆盖。
- **锁屏联动说明**：若系统锁屏当前使用 Windows 聚焦或幻灯片，Aurora 不会强行覆盖，可在设置窗口「锁屏与登录」页点击「打开锁屏设置」切换为静态图片后再启用自动同步。

---

## v1.0 性能基线（预览模式，3 轮 × 5 分钟）

使用 `windows/tests/Measure.ps1` 在 Windows 11 x64（20 逻辑线程，预热 60 秒、每秒采样 1 次、持续 300 秒）连续测试 3 轮，统计主进程与恢复守护进程合计开销：

- **常驻私有工作集（P95）**：约 `26.4 – 26.7 MiB`（目标 ≤ 30 MiB）
- **空闲平均 CPU 占用**：约 `0.0023%`（目标 ≤ 0.1%）
- **静止 GPU 渲染**：Dock 位图仅在内容变化时上传至 DirectComposition，静止时无持续重绘

---

## 从源码构建与测试

构建环境需要 Windows x64、CMake 3.18+、MinGW-w64（或 MSVC）及 Windows 内置 `csc.exe`；首次拉取/转换素材需 `curl.exe`、`tar.exe` 与 Node.js (`sharp`)。

```powershell
# 完整构建、运行自测并生成发布包 build\release\Aurora-Desktop-Windows-x64-v1.1.zip
powershell -ExecutionPolicy Bypass -File windows\build.ps1

# 使用已有 build\media 离线构建
powershell -ExecutionPolicy Bypass -File windows\build.ps1 -Offline

# 在独立解压目录执行，测试数据写入同级 checks 目录
.\Aurora.exe --selftest
.\Aurora.exe --test-preview

# 运行性能基准测试（请在独立安装目录执行）
powershell -ExecutionPolicy Bypass -File windows\tests\Measure.ps1 -Exe build\bench\Aurora.exe
```

---

## 许可与致谢

- 项目本体遵循 [GNU GPL v3.0](LICENSE) 协议。
- 内置壁纸来源：[Studio Ghibli](https://www.ghibli.jp/info/013409/) 官方剧照（仅供个人桌面学习与美化使用）。
- 图标素材来源：[WhiteSur-icon-theme](https://github.com/vinceliuice/WhiteSur-icon-theme)（许可见 `media/icons/COPYING`）。
- 鼠标指针来源：[Bibata Modern Ice](https://github.com/ful1e5/Bibata_Cursor)（许可见 `media/cursors/LICENSE.txt`）。
