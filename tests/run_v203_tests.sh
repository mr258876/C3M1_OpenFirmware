#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
O=$(mktemp -d);trap 'rm -rf "$O"' EXIT
P=C3M1_Camera/Core
python3 tools/gen_color_dist_565.py
F=(-std=c11 -O2 -Wall -Wextra -Werror -DC3_SCORE_FULL_SP_ONLY=1 -DC3_PEAK_FULL_SP_ONLY=1 -DC3_PEAK_EXPERIMENT=4 -DC3_PEAK_SP_CENTER_W=256 -I"$P/Inc")
for mode in GREEN LUMA COLOR FAST RGB565; do
    green=0; rgb=1; color=0; fast=0; full=0
    case "$mode" in GREEN) green=1; rgb=0;; COLOR) color=1;; FAST) color=1; fast=1;; RGB565) color=1; fast=1; full=1;; esac
    echo "Focus regression: $mode"
    cc "${F[@]}" -DC3_FOCUS_GREEN=$green -DC3_FOCUS_RGB_RAM=$rgb -DC3_FOCUS_COLOR=$color -DC3_FOCUS_COLOR_FAST=$fast -DC3_FOCUS_COLOR_565=$full -DEXPECT_SP_W=256 tests/test_v203_focus.c "$P"/Src/{c3_focus,c3_settings}.c -o "$O/roi"
    "$O/roi"
done
F+=(-DC3_FOCUS_GREEN=1)
cc "${F[@]}" tests/test_v203_menu.c "$P"/Src/{c3_focus,c3_settings,c3_ui_nav}.c -o "$O/menu"
"$O/menu"
cc "${F[@]}" -Itests/flash_mock tests/test_flash_migration.c "$P"/Src/{c3_settings,c3_settings_flash}.c -o "$O/flash"
"$O/flash"
