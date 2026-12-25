# Aurora Desktop

> A lightweight, WhiteSur-inspired desktop suite for **Ubuntu GNOME** and **Windows 11**: translucent top bar with Open-Meteo weather, auto-hide floating Dock with hover window previews & Peek Mode, WhiteSur Alt icons, paired light/dark wallpapers, and verified one-click restore back to your original desktop.

[![Ubuntu](https://img.shields.io/badge/Ubuntu-26.04%20LTS-E95420?logo=ubuntu&logoColor=white)](#requirements-ubuntu-gnome)
[![GNOME](https://img.shields.io/badge/GNOME%20Shell-50%20%2F%20Wayland-4A86CF?logo=gnome&logoColor=white)](#requirements-ubuntu-gnome)
[![Windows 11](https://img.shields.io/badge/Windows%2011-Native%20C%2B%2B%20x64-0078D6?logo=windows11&logoColor=white)](#windows-11-edition)
[![License](https://img.shields.io/badge/License-GPL--3.0-blue.svg)](LICENSE)

**English** | [简体中文](README_zh.md)

[**Download v1.2.3 for Windows 11 x64**](https://github.com/Qingyun0118/Aurora-Desktop/releases/download/v1.2.3/Aurora-Desktop-Windows-x64-v1.2.3.zip) · [Release notes](https://github.com/Qingyun0118/Aurora-Desktop/releases/tag/v1.2.3) · [Windows guide (中文)](windows/README.md)

![Aurora Desktop Light Overview](docs/screenshots/light-desktop.png)

---

## Highlights

- **Translucent WhiteSur Top Bar** — Clean 28px panel with customizable light/dark opacity, WhiteSur Ubuntu Activities logo, crisp zero-trail dropdown menus, and a lightweight manual-city **Open-Meteo** weather widget (no system geolocation, pauses on lock screen).
- **Auto-Hide Floating Dock + Window Previews & Peek** — Built directly on native **Ubuntu Dock** (no second dock, no background daemon). Auto-hides whenever the pointer leaves, stays completely hidden in fullscreen, shows multi-window hover thumbnails, and reveals full windows in **Peek Mode** without stealing focus.
- **Unified Window Controls & Glassy Files** — Right-aligned yellow/green/red circular buttons with backdrop grey dimming across both **GTK 3** and **GTK 4 / libadwaita** apps (Files, Settings, Ptyxis Terminal, Calculator, Calendar, etc.), plus a toggleable **Glassy** stylesheet scoped exclusively to Nautilus.
- **8 Accent Colors & One-Click Light/Dark Sync** — Synchronizes Shell theme, GTK 3 variant, system accent color, icon theme (`Aurora-WhiteSur` light / `Aurora-WhiteSur-dark` dark for crisp white tray icons like `fcitx5`), and paired wallpapers.
- **WhiteSur Alt Icons & Bibata Modern Ice Cursor** — Rounded macOS-style app icons (automatically adapts WeChat, Zotero, and Ubuntu App Center when installed) paired with crisp 24px `Bibata-Modern-Ice` cursors.
- **Lock Screen & Optional GDM Login Theme** — Dedicated `unlock-dialog` CSS extension for `Super+L` lock screen, plus an isolated, reversible GDM login theme using `update-alternatives` without touching PAM or stock Yaru files.
- **Guaranteed Reversible Restore** — Snapshots every modified GSettings user value, file, symlink, launcher, extension, and GTK 4 CSS rule before making changes. Revert cleanly to your original Ubuntu desktop at any time with `./aurora restore` or `./aurora restore --all`.

---

## Showcase

<table>
  <tr>
    <td width="50%">
      <img src="docs/screenshots/light-desktop.png" alt="Light Desktop & Glassy Nautilus" />
      <br /><sub><b>Light Mode</b> · Translucent top bar, Ubuntu logo, weather & Glassy Nautilus with unified GTK 4 window buttons</sub>
    </td>
    <td width="50%">
      <img src="docs/screenshots/dark-center.png" alt="Dark Mode & Aurora Control Center" />
      <br /><sub><b>Dark Mode & Control Center</b> · One unified Aurora app for mode switching, 8 accents & window controls</sub>
    </td>
  </tr>
  <tr>
    <td width="50%">
      <img src="docs/screenshots/wallpapers.png" alt="Paired Light/Dark Wallpapers" />
      <br /><sub><b>Paired Wallpaper Gallery</b> · 10 official Studio Ghibli stills + local image picker, remembered per mode</sub>
    </td>
    <td width="50%">
      <img src="docs/screenshots/dock-previews.png" alt="Dock Hover Window Previews" />
      <br /><sub><b>Dock Hover Previews</b> · Multi-window thumbnails on Ubuntu Dock & focused vs. backdrop button dimming</sub>
    </td>
  </tr>
  <tr>
    <td width="50%">
      <img src="docs/screenshots/dock-peek.png" alt="Dock Window Peek Mode" />
      <br /><sub><b>Dock Window Peek</b> · Hover a thumbnail to preview the full window without changing focus</sub>
    </td>
    <td width="50%">
      <img src="docs/screenshots/lock-login.png" alt="Lock Screen & GDM Login" />
      <br /><sub><b>Lock & Optional GDM Login</b> · Light-weight centered clock, circular avatar & frosted password pill</sub>
    </td>
  </tr>
</table>

---

## Windows 11 Edition

[Download the portable v1.2.3 ZIP (7.90 MiB)](https://github.com/Qingyun0118/Aurora-Desktop/releases/download/v1.2.3/Aurora-Desktop-Windows-x64-v1.2.3.zip). Quit any previous version, extract the entire archive to a permanent folder and run `Aurora.exe` to preview the desktop. Select **启用 Aurora 桌面** to enable it. Your pinned apps and custom delays carry over.

<table>
  <tr>
    <td width="50%">
      <img src="docs/screenshots/win-light.png" alt="Windows 11 Light Mode" />
      <br /><sub><b>Windows 11 · Light Mode</b> · Translucent top bar with Windows 11 logo, vector weather icon, color-coded battery % &amp; floating WhiteSur Alt Dock</sub>
    </td>
    <td width="50%">
      <img src="docs/screenshots/win-dark.png" alt="Windows 11 Dark Mode & Control Center" />
      <br /><sub><b>Windows 11 · Dark Mode &amp; Control Center</b> · 6-tab settings window, 8 accent colors, low-battery yellow indicator &amp; dynamic full Recycle Bin</sub>
    </td>
  </tr>
  <tr>
    <td width="50%">
      <img src="docs/screenshots/win-wallpapers.png" alt="Windows 11 Paired Wallpapers" />
      <br /><sub><b>Paired Wallpaper Gallery</b> · 10 Studio Ghibli stills + local image picker, remembered separately for Light &amp; Dark modes</sub>
    </td>
    <td width="50%">
      <img src="docs/screenshots/win-settings.png" alt="Windows 11 Top Bar & Weather Settings" />
      <br /><sub><b>Top Bar &amp; Weather Settings</b> · Independent light/dark opacity &amp; privacy-first Open-Meteo city weather</sub>
    </td>
  </tr>
  <tr>
    <td width="50%">
      <img src="docs/screenshots/win-dock.png" alt="Dock hover presets and timing controls" />
      <br /><sub><b>Dock</b> · Choose a preset or adjust the thumbnail and Peek delays separately.</sub>
    </td>
    <td width="50%">
      <img src="docs/screenshots/win-appearance.png" alt="Appearance and launch at sign-in settings" />
      <br /><sub><b>Appearance</b> · Pick an accent color, choose a cursor and control launch at sign-in.</sub>
    </td>
  </tr>
</table>

### What's new in Windows v1.2.3

<table>
  <tr>
    <td width="50%">
      <img src="docs/screenshots/v1.2.2-fig1.png" alt="Windows 11 v1.2.2 Top Bar, Direct Tray, IME Indicator and Dock Preview" />
      <br /><sub><b>v1.2.2 · Top Bar, Direct Tray &amp; Dock</b> · Direct tray app icons on the left, live IME status (<code>中拼</code>) on the right, Dock hover window preview &amp; 9-dot Desktop Drawer</sub>
    </td>
    <td width="50%">
      <img src="docs/screenshots/v1.2.2-fig2.png" alt="Windows 11 v1.2.2 Desktop Groups" />
      <br /><sub><b>v1.2.2 · Desktop Groups</b> · Organize desktop shortcuts into frosted-glass virtual groups without moving files; double-click empty space to hide or restore together</sub>
    </td>
  </tr>
</table>

- **Top bar & direct tray** — Interact directly with supported tray apps (click/double-click/right-click without popping up the Windows taskbar) and see the current input method and Chinese/English mode (`中拼`). Click the indicator to cycle keyboard layouts or right-click for language settings. Use `⌃` for the native tray.
- **Desktop groups** — Enable grouping in settings and organize items into custom virtual zones without moving files. Double-click empty desktop space to hide or restore icons and groups together.
- **Desktop drawer** — Click the Dock 9-dot grid to search desktop items by name, Pinyin or initials, even when icons are hidden.
- **Icon and memory use** — Windows and Linux share the new Aurora app icon. Windows reuses the Dock bitmap, releases idle icon caches and fixes a disappearing unassigned group.
- **v1.2.2.1 fixes** — Apps launched from Aurora now spawn under `explorer.exe` via Shell COM so minimized-to-tray apps (e.g. WeChat) never fold under `Aurora Desktop` in Task Manager; eliminated a `TaskbarCreated` self-broadcast loop and elevated-window Z-order conflict that caused desktop icons/zones to flicker; and added automatic Z-order recovery for the tray proxy.
- **v1.2.3 fixes** — Fixed the tray proxy intercepting `SHAppBarMessage` shared memory so the primary monitor top work area (`rcWork.top`) is reliably reserved and third-party AppBar requests are cleanly re-marshaled to Explorer; prevented maximized windows from being misclassified as fullscreen and added `ABN_FULLSCREENAPP` / move-size / minimize hooks so the top bar never vanishes on maximized apps; and automatically nudges normal app windows (such as Snipping Tool) whose titlebar opens under the top bar below it so window buttons stay clickable.

### Dock and sign-in options

- **Fewer accidental previews.** Touch the bottom center of the primary screen to reveal the Dock. Hover over a running app to see thumbnails, then hover over a thumbnail to enter Peek. In preview mode, the trigger sits just above the Windows taskbar.
- **Three hover speeds.** Fast, Standard (default) and Relaxed set the thumbnail and Peek delays to 150/250, 250/400 and 450/650 ms respectively. Adjust either delay in 50 ms steps.
- **Drag from the desktop.** Drag an `.exe` or an application shortcut (`.lnk`) to the bottom edge, then release it at the insertion line. Dropping the same launcher moves it. Shortcuts with different launch arguments stay separate.
- **Reorder by dragging.** Move any app, including File Explorer. Drag a running app into the pinned section to keep it there, or drag a pin upward until **移除** appears to unpin it. Reorder system tools on their side of the divider.
- **Launch at sign-in.** The switch in Appearance is on by default. Aurora registers only after you first enable the desktop successfully. Quitting keeps sign-in enabled. Turn the switch off, return to preview or run a full restore to stop automatic launch.

### Windows runtime and recovery

Aurora uses native C++17, Win32, Direct2D and DWM. The translucent top bar provides a clock, weather, battery status and access to the system tray. A helper runs on demand for weather and lock screen updates.

Press `Ctrl + Alt + F11` for settings or `Ctrl + Alt + F12` to quit and restore the taskbar. Run `Restore.cmd` to restore the wallpaper and lock screen as well. See the [Windows guide and build instructions (中文)](windows/README.md).

---

## Requirements (Ubuntu GNOME)

- **Tested environment**: Ubuntu 26.04 LTS · GNOME Shell 50 · Wayland · Ubuntu Dock (`ubuntu-dock@ubuntu.com`)
- **UI language note**: The Aurora Control Center UI and CLI messages are currently in Simplified Chinese.
- **Core system packages**:
  ```bash
  sudo apt update && sudo apt install -y \
    git curl sassc python3-gi gir1.2-gtk-4.0 gir1.2-adw-1 gnome-shell-extensions
  ```
- **Optional packages (only needed if you want to build & install the GDM login screen theme)**:
  ```bash
  sudo apt install -y gcc pkg-config libgdk-pixbuf-2.0-dev libglib2.0-dev-bin
  ```

---

## Quick Install

> Run as your normal desktop user — **do not** run with `sudo`.

```bash
git clone https://github.com/<your-username>/Aurora-Desktop.git
cd Aurora-Desktop
./install.sh
```

What `./install.sh` does automatically:
1. Checks required commands, GTK 4 / Adwaita bindings, and the `User Themes` extension.
2. Fetches upstream assets into local `assets/` (`WhiteSur-gtk-theme`, `WhiteSur-icon-theme`, `Bibata-Modern-Ice` cursor) and downloads the 10 official Studio Ghibli stills into `wallpapers/`.
3. Builds private Aurora themes and WhiteSur Alt icons inside `build/` without modifying system themes.
4. Snapshots your current Ubuntu desktop settings and files to `~/.local/state/aurora-desktop/`, then applies Aurora Desktop. *(If anything fails mid-install on a fresh setup, Aurora automatically rolls back to your original desktop.)*

Want to inspect or build assets first without changing your desktop yet?
```bash
./install.sh --setup-only   # Fetch & build only
./aurora apply              # Apply when ready
```

### After Installation
1. **Log out and log back in once** so GNOME Shell on Wayland discovers and activates the 3 Aurora extensions (`aurora-weather`, `aurora-lock`, `aurora-previews`).
2. Press **`Super`** and search **`Aurora`** to open the unified 7-page Control Center.
   - **Right-click** the `Aurora` icon for quick actions: *Switch Light/Dark*, *Wallpapers*, *Dock & Previews*, and *Top Bar & Weather*.
3. *(Optional)* To apply the matching blurred login screen (GDM), open **Aurora → 锁屏与登录 (Lock & Login) → 安装 (Install)**, or run:
   ```bash
   ./aurora gdm-install
   ```

> **Keep the `Aurora-Desktop` folder in place while active.** Your installed theme, icon, cursor, and launcher symlinks point into this directory. Always run `./aurora restore` before moving or deleting the repository.

---

## Daily Usage

### Control Center Pages
Open via `Super → Aurora` or `./aurora settings`:

| Page | Controls |
| --- | --- |
| **外观 (Appearance)** | Light/Dark switch cards, 8 accent colors, unified GTK 4 window buttons toggle |
| **状态栏 (Top Bar)** | Open-Meteo city search (no geolocation), Ubuntu logo toggle, light/dark panel opacity |
| **Dock** | Window hover thumbnails toggle, popup/animation timing, Peek Mode toggle, delay & opacity |
| **文件管理器 (Files)** | Independent Glassy Nautilus stylesheet toggle |
| **壁纸 (Wallpapers)** | 10 curated light/dark wallpapers + local image picker (remembered independently per mode) |
| **锁屏与登录 (Lock & Login)** | Lock screen stylesheet toggle (`Super+L`) + optional system GDM install/restore |
| **备份与恢复 (Backup & Restore)** | One-click restore back to your original Ubuntu desktop + backup path info |

### CLI Reference

```bash
./aurora settings               # Open the unified Control Center
./aurora toggle                 # Toggle Light / Dark mode (syncs Shell, GTK, icons & wallpaper)
./aurora light                  # Switch to Light mode
./aurora dark                   # Switch to Dark mode
./aurora accent blue            # Set accent: blue purple pink red orange yellow green grey
./aurora wallpapers             # Open the Wallpaper page
./aurora wallpaper /path/to.jpg # Set a custom local wallpaper for the current mode
./aurora restore-pair           # Restore your remembered Light/Dark wallpaper pair
./aurora dock                   # Open the Dock & Window Previews page
./aurora weather                # Open the Top Bar & Weather page
./aurora status                 # Verify settings, symlinks, GTK 4 imports, extensions & GDM
./aurora refresh-icons          # Refresh pinned desktop icons after upstream app updates
./aurora gdm-install            # (Optional) Install Aurora GDM login theme (requires pkexec)
./aurora gdm-restore            # Restore system default Yaru GDM login theme
```

---

## Restore & Uninstall (Back to Original Ubuntu)

Aurora is designed so you can safely try it and return to your exact pre-install Ubuntu desktop at any time.

### Option 1 — Restore from the GUI
Open **`Aurora` → `备份与恢复` (Backup & Restore) → `还原…` (Restore)** and confirm.
*(If you also installed the optional GDM login theme, the dialog will notify you to click **恢复 (Restore)** in the `锁屏与登录` tab or run `./aurora gdm-restore`.)*

### Option 2 — Restore from the Terminal

```bash
cd Aurora-Desktop

# Restore personal desktop settings (themes, Dock, cursor, wallpapers, GTK 4 CSS, extensions, launchers)
# If GDM is still using Aurora, this command will print a reminder.
./aurora restore

# Or restore BOTH personal desktop AND system GDM login screen in one command:
./aurora restore --all
```

### What Restore Guarantees
| Area | Restored Behavior |
| --- | --- |
| **GNOME Settings** | Every modified key (`interface`, `background`, `dash-to-dock`, `wm.preferences`, `user-theme`, `shell`) is restored to its exact original user value — or cleanly reset if it was previously unset (default). |
| **Extensions** | Unloads Aurora extensions (`aurora-lock`, `aurora-weather`, `aurora-previews`), waits for GNOME Shell to release their stylesheets before deleting files, and **preserves any third-party extensions** you installed after Aurora. |
| **GTK 4 CSS** | Removes only Aurora's tagged `@import` lines from `~/.config/gtk-4.0/gtk.css`; preserves any custom rules you had before or added later (deletes `gtk.css` only if it did not exist originally and is now empty). |
| **Files & Symlinks** | Removes Aurora theme/icon/cursor symlinks, the unified `Aurora` launcher, and empty weather cache dirs; restores any pre-existing symlinks/launchers and **never overwrites files you manually edited**. |
| **System GDM** | `./aurora gdm-restore` (or `./aurora restore --all`) restores the exact original `update-alternatives` mode (`auto`/`manual`) and Yaru target, and removes `/usr/local/share/aurora-desktop/gdm-theme.gresource`. |
| **Safety Net** | Saves a pre-restore snapshot inside `~/.local/state/aurora-desktop/` before reverting. You can re-apply anytime with `./aurora apply`. |

After restoring, **log out and log back in once** to ensure GNOME Shell fully clears session state. Once verified, you can safely delete the `Aurora-Desktop` directory (and optionally `~/.local/state/aurora-desktop/`).

---

## Verification & Automated Tests

The test suite runs against isolated temporary directories and an in-memory / keyfile GSettings backend (never mutating your live settings):

```bash
/usr/bin/python3 -m unittest discover -s tests -v  # Unit tests incl. fresh Ubuntu -> apply -> mutate -> full restore
/usr/bin/python3 tests/restore_drill.py            # Replays your real live v1+v2 backup in isolation & verifies full restore
/usr/bin/python3 tests/center.py                   # Exercises all 7 Control Center pages & GTK 4 CSS parsing
/usr/bin/python3 tests/shell.py                    # Headless Wayland GNOME Shell 50 integration test
/usr/bin/python3 tests/session.py                  # Read-only verification of the active user session
/usr/bin/python3 tests/cursor.py                   # Xcursor resolution check
gjs tests/dock.js                                  # Ubuntu Dock auto-hide & fullscreen logic tests
```

---

## Credits & License

- **Project License**: [GNU General Public License v3.0](LICENSE)
- **Upstream Projects** (fetched directly from their official sources during `./install.sh`, not redistributed in Git):
  - [WhiteSur GTK Theme](https://github.com/vinceliuice/WhiteSur-gtk-theme) by vinceliuice
  - [WhiteSur Icon Theme](https://github.com/vinceliuice/WhiteSur-icon-theme) by vinceliuice (`--alternative` variant)
  - [Bibata Cursor](https://github.com/ful1e5/Bibata_Cursor) by ful1e5 (`Bibata-Modern-Ice`)
  - Weather data by [Open-Meteo](https://open-meteo.com/) & GeoNames
- **Wallpapers**: The 10 optional wallpapers are downloaded directly from the official [Studio Ghibli Works Gallery](https://www.ghibli.jp/works/) at setup time and are **not** bundled in this repository. All artwork copyright belongs to Studio Ghibli.
