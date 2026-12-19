#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

if [[ "${EUID}" -eq 0 ]]; then
  echo "请以当前桌面普通用户运行 ./install.sh，不要使用 sudo。" >&2
  exit 1
fi

SETUP_ONLY=0
for arg in "$@"; do
  case "$arg" in
    --setup-only) SETUP_ONLY=1 ;;
    -h|--help)
      cat <<'EOF'
Usage: ./install.sh [--setup-only]

  --setup-only   Fetch upstream assets and build local themes/icons without modifying desktop settings.
  (default)      Prepare assets/builds and apply Aurora Desktop to the current user session.

Restore to original Ubuntu desktop at any time:
  ./aurora restore        # Restore personal desktop settings
  ./aurora restore --all  # Restore personal desktop + system GDM login screen
EOF
      exit 0
      ;;
    *)
      echo "未知参数：$arg（支持 --setup-only / --help）" >&2
      exit 2
      ;;
  esac
done

"$ROOT/aurora" setup

if [[ "$SETUP_ONLY" -eq 1 ]]; then
  echo "素材和构建已完成。准备好应用时请运行：$ROOT/aurora apply"
  exit 0
fi

"$ROOT/aurora" apply

cat <<EOF

Aurora Desktop 已应用完成！接下来建议：
  1. 保存工作并注销重新登录一次，使新的天气、锁屏与 Dock 窗口预览扩展生效。
  2. 按 Super 搜索「Aurora」打开统一控制中心（右键图标可快捷切换深浅色/壁纸/Dock/天气）。
  3. （可选）在「锁屏与登录」页点击「安装」或运行 ./aurora gdm-install 启用开机登录界面主题。
  4. 如需完整回退到安装前的原始 Ubuntu 桌面，随时运行：
       ./aurora restore        # 还原个人桌面
       ./aurora restore --all  # 同时还原个人桌面与系统 GDM 登录界面
EOF
