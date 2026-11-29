#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
O=$(mktemp -d);trap 'rm -rf "$O"' EXIT
P=C3M1_Camera/Core
F=(-std=c11 -O2 -Wall -Wextra -Werror -DC3_SCORE_FULL_SP_ONLY=1 -DC3_PEAK_FULL_SP_ONLY=1 -DC3_PEAK_EXPERIMENT=4 -DC3_PEAK_SP_CENTER_W=256 -I"$P/Inc")
for rgb in 0 1; do
    echo "Focus regression: RGB RAM=$rgb"
    cc "${F[@]}" -DC3_FOCUS_GREEN=$((1-rgb)) -DC3_FOCUS_RGB_RAM=$rgb -DEXPECT_SP_W=256 tests/test_v203_focus.c "$P"/Src/{c3_focus,c3_settings}.c -o "$O/roi"
    "$O/roi"
done
F+=(-DC3_FOCUS_GREEN=1)
cc "${F[@]}" tests/test_v203_menu.c "$P"/Src/{c3_focus,c3_settings,c3_ui_nav}.c -o "$O/menu"
"$O/menu"
cc "${F[@]}" -Itests/flash_mock tests/test_flash_migration.c "$P"/Src/{c3_settings,c3_settings_flash}.c -o "$O/flash"
"$O/flash"
