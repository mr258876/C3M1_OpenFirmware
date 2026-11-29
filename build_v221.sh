#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export C3_POSTSHOT_KEEP_BG=1
# Default to RGB444 distance LUT. COLOR_FAST=0 keeps full RGB565 channel
# gradients; COLOR=0 retains weighted luma; RGB_RAM=0 selects green.
export C3_FOCUS_RGB_RAM="${C3_FOCUS_RGB_RAM:-1}"
export C3_FOCUS_COLOR="${C3_FOCUS_COLOR:-$C3_FOCUS_RGB_RAM}"
export C3_FOCUS_COLOR_FAST="${C3_FOCUS_COLOR_FAST:-$C3_FOCUS_COLOR}"
export C3_FOCUS_COLOR_565="${C3_FOCUS_COLOR_565:-0}"
export C3_BUILD_TAG="${C3_BUILD_TAG:-V221_POSTSHOT_ACR8_F2}"
bash build_v220.sh
