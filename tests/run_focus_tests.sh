#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 tools/gen_color_dist_565.py
O=$(mktemp -d); trap 'rm -rf "$O"' EXIT
P=C3M1_Camera/Core
cc -std=c11 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-unused-but-set-parameter -I"$P/Inc" tests/test_focus_rgb565.c "$P"/Src/{c3_focus,c3_settings}.c -o "$O/focus"
"$O/focus"
