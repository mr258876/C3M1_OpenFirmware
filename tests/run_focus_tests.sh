#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 tools/gen_color_dist_565.py
O=$(mktemp -d); trap 'rm -rf "$O"' EXIT
P=C3M1_Camera/Core
F=(-std=c11 -O2 -Wall -Wextra -Werror -DC3_SCORE_FULL_SP_ONLY=1 -DC3_PEAK_FULL_SP_ONLY=1 -DC3_PEAK_EXPERIMENT=4 -DC3_PEAK_SP_CENTER_W=256 -DC3_FOCUS_GREEN=0 -DC3_FOCUS_RGB_RAM=1 -DC3_FOCUS_COLOR=1 -DC3_FOCUS_COLOR_FAST=1 -DC3_FOCUS_COLOR_565=1 -I"$P/Inc")
cc "${F[@]}" -DEXPECT_SP_W=256 tests/test_focus_rgb565.c "$P"/Src/{c3_focus,c3_settings}.c -o "$O/focus"
"$O/focus"
cc "${F[@]}" tests/test_focus_menu.c "$P"/Src/{c3_focus,c3_settings,c3_ui_nav}.c -o "$O/menu"
"$O/menu"
cc "${F[@]}" -Itests/flash_mock tests/test_flash_migration.c "$P"/Src/{c3_settings,c3_settings_flash}.c -o "$O/flash"
"$O/flash"
