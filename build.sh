#!/usr/bin/env bash
# Fixed production recipe captured from the hardware-validated dev build.
# Preserve the compiler arguments, translation-unit order and LTO link order.
set -euo pipefail
cd "$(dirname "$0")"
HERE="$PWD"
P="$HERE/C3M1_Camera"
O="$HERE/build"
if [[ -n "${C3_BUILD_TAG:-}" ]]; then
  [[ "$C3_BUILD_TAG" =~ ^[A-Za-z0-9_-]+$ ]] || exit 2
  O="${O}_${C3_BUILD_TAG}"
fi
mkdir -p "$O"
CC="${CLANG:-clang}"
OBJCOPY="${LLVM_OBJCOPY:-llvm-objcopy}"
python3 tools/gen_color_dist_565.py
I=(
  "-I$HERE/C3M1_Camera/Core/Inc"
  "-I$HERE/C3M1_Camera/FATFS/App"
  "-I$HERE/C3M1_Camera/FATFS/Target"
  "-I$HERE/C3M1_Camera/Middlewares/Third_Party/FatFs/src"
  "-I$HERE/C3M1_Camera/Middlewares/Third_Party/FatFs/src/drivers"
  "-I$HERE/C3M1_Camera/Drivers/BSP/OV7725"
  "-I$HERE/C3M1_Camera/Drivers/SYSTEM/sys"
  "-I$HERE/C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Inc"
  "-I$HERE/C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Inc/Legacy"
  "-I$HERE/C3M1_Camera/Drivers/CMSIS/Device/ST/STM32F1xx/Include"
  "-I$HERE/C3M1_Camera/Drivers/CMSIS/Include"
  "-I$HERE/compat"
)
CFLAGS=(
  --target=arm-none-eabi -mcpu=cortex-m3 -mthumb -munaligned-access
  -std=gnu11 -Os -g -ffunction-sections
  -fdata-sections -ffreestanding -fno-builtin -DSTM32F103xE
  -DUSE_HAL_DRIVER -Wno-unused-parameter -DC3_DMA_UNPACK=0 -DC3_FOCUS_GREEN=0
  -DC3_FOCUS_RGB_RAM=1 -DC3_FOCUS_COLOR=1 -DC3_FOCUS_COLOR_FAST=1 -DC3_FOCUS_COLOR_565=1
  -DC3_LIVE_PROFILE=0 -DC3_PEAK_FULL_SP_ONLY=1 -DC3_SCORE_FULL_SP_ONLY=1 -DC3_PEAK_SP_CENTER_W=256
  -DC3_FIFO_DMA_LIVE_ROWS=4 -DC3_FIFO_DMA_LIVE_TICKS=14 -DC3_FIFO_DMA_LOAD=0 -DC3_FIFO_DMA_HIGH=0
  -DC3_FIFO_DMA_MARGIN=0 -DC3_FIFO_DMA_PROBE=0 -DC3_PEAK_EXPERIMENT=4 -DC3_PEAK_PROFILE=0
  -DC3_ZOOM_AE_LOCK=1 -DC3_METER_DIAG=0 -flto=full -DC3_OVERLAY_OPT=3
  -DC3_PEAK_OPT=0 -DC3_PEAK_CENTER_ONLY=1 -DC3_OVERLAY_DIAG=0 -DC3_ROW_PACK16=0
  -DC3_FIFO_ROW_ARM=0 -DC3_PREVIEW_ROW_OPT=2 -DC3_FIFO_CPU_BURST_BYTES=0 -DC3_LCD_DMA_ENABLE=1
  -DC3_STAGE_PROFILE=0 -DC3_ROW_DETAIL_PROFILE=0 -DC3_PROFILE_HUD=0 -DC3_BOOT_OVERLAP=1
  -DC3_BOOT_DIAG=0 -DC3_PLAYBACK_ENABLE=1 -DC3_ZOOM_LOCK_DIAG=0 -DC3_I18N=1
  -DC3_UI_ICONS=1 -DC3_MENU_ACTIONS=1 -DC3_FUNCTION_MENU=1 -DC3_STARTUP_HINT=1
  -DC3_LANGUAGE_SETUP=1 -DC3_LANGUAGE_LAYOUT=1 -DC3_DEFAULTS_V218=1 -DC3_POSTSHOT=1
  -DC3_POSTSHOT_IMMEDIATE=1 -DC3_POSTSHOT_KEEP_BG=1 -DC3_LCD_POWER_SETTLE_MS=500u -DC3_CAM_POWER_SETTLE_MS=1000u
  -DC3_SCCB_MAIN_HALF_US=50u -DC3_RGB_VERIFY_WARN_ONLY=1 -DC3_SCCB_FLOAT_READ=1 -DC3_SCCB_RESTART_VERIFY=1
  -DC3_RAW_VERIFY_WARN_IF_FF=0 -DC3_CAM_COM3_RGB=0xD0u -DC3_CAM_COLOR_BAR=0 -DC3_DNG_DYNAMIC_WB=1
  -DC3_DNG_EXPERIMENTAL_MATRIX=1 -DC3_DNG_TINT_REVERSE=1 -DC3_DNG_CALIBRATION_D50=1 -DC3_DNG_SOFT_PROFILE=1
  -DC3_DNG_BLACK_CALIBRATION=1 -DC3_DNG_ACR_MODE=1 -DC3_RGB_PLL4_DEFAULT=1 -DC3_TEST_PCLK_INV=0
  -DC3_TEST_PLL4=0 -DC3_TEST_PLL6=0 -DC3_TEST_CLKDIV2=0 -DC3_COLOR_SWATCH_DIAG=0
  -DC3_PREVIEW_PROBE=0 -DC3_FIFO_PROBE=0 -DC3_NO_SAVED=1 -DC3_SDIO_TX_DMA=1
  -DC3_RAW_FREEZE_AWB=1 -DC3_OSD_SHUTTER_TIME=1 -DC3_SAVED_HOLD_MS=100 -DC3_FAST_PREVIEW_CONTROL=1
  -DC3_FAST_RAW_SWITCH=1 -DC3_FAST_RGB_RESTORE=1 -DC3_FAST_BMP_ENABLE=1 -DC3_RAW_LOCK_EXPOSURE=1
  -DC3_RAW_CLKRC=0 -DC3_RAW_BLC_ENABLE=1 -DC3_DNG_SETTLE_LOCKED=6 -DC3_DNG_VSYNC_SETTLE=1
  -DC3_DNG_FAST_SETTLE_FRAMES=2 -DC3_RGB_EXHCL=0x80u -DC3_SHUTTER_DYNAMIC_TIMING=1 -DC3_4X_FAST_8000=1
  -DC3_SHUTTER_DATASHEET_TIMING=1 -DC3_SENSOR_PCLK_HZ=12000000u
)
FILES=(
  C3M1_Camera/Core/Src/main.c
  C3M1_Camera/Core/Src/c3_i18n.c
  C3M1_Camera/Core/Src/gpio.c
  C3M1_Camera/Core/Src/fsmc.c
  C3M1_Camera/Core/Src/sdio.c
  C3M1_Camera/Core/Src/stm32f1xx_it.c
  C3M1_Camera/Core/Src/system_stm32f1xx.c
  C3M1_Camera/Core/Src/c3_camera.c
  C3M1_Camera/Core/Src/c3_sd_dma_write.c
  C3M1_Camera/Core/Src/c3_sleep.c
  C3M1_Camera/Core/Src/c3_battery.c
  C3M1_Camera/Core/Src/c3_lcd_dma.c
  C3M1_Camera/Core/Src/c3_fifo_probe.c
  C3M1_Camera/Core/Src/c3_fifo_dma_probe.c
  C3M1_Camera/Core/Src/c3_zoom.c
  C3M1_Camera/Core/Src/c3_frame_sched.c
  C3M1_Camera/Core/Src/c3_lcd.c
  C3M1_Camera/Core/Src/c3_font.c
  C3M1_Camera/Core/Src/c3_osd.c
  C3M1_Camera/Core/Src/c3_focus.c
  C3M1_Camera/Core/Src/c3_fps.c
  C3M1_Camera/Core/Src/c3_buttons.c
  C3M1_Camera/Core/Src/c3_input.c
  C3M1_Camera/Core/Src/c3_exposure.c
  C3M1_Camera/Core/Src/c3_meter.c
  C3M1_Camera/Core/Src/c3_ui_nav.c
  C3M1_Camera/Core/Src/c3_settings.c
  C3M1_Camera/Core/Src/c3_settings_flash.c
  C3M1_Camera/Core/Src/c3_menu.c
  C3M1_Camera/Core/Src/c3_capture_recovery.c
  C3M1_Camera/Core/Src/c3_storage.c
  C3M1_Camera/Core/Src/c3_dng.c
  C3M1_Camera/Core/Src/c3_bmp.c
  C3M1_Camera/Core/Src/c3_play_decode.c
  C3M1_Camera/Core/Src/c3_playback.c
  C3M1_Camera/Drivers/SYSTEM/delay/delay.c
  C3M1_Camera/Drivers/BSP/EXTI/exti.c
  C3M1_Camera/Drivers/BSP/OV7725/sccb.c
  C3M1_Camera/Drivers/BSP/OV7725/ov7725.c
  C3M1_Camera/FATFS/App/fatfs.c
  C3M1_Camera/FATFS/Target/bsp_driver_sd.c
  C3M1_Camera/Middlewares/Third_Party/FatFs/src/ff.c
  C3M1_Camera/Middlewares/Third_Party/FatFs/src/diskio.c
  C3M1_Camera/Middlewares/Third_Party/FatFs/src/ff_gen_drv.c
  C3M1_Camera/Middlewares/Third_Party/FatFs/src/drivers/sd_diskio.c
  C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal.c
  C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_cortex.c
  C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_gpio.c
  C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_gpio_ex.c
  C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_rcc.c
  C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_rcc_ex.c
  C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_flash.c
  C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_flash_ex.c
  C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_sram.c
  C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_ll_fsmc.c
  C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_sd.c
  C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_ll_sdmmc.c
  C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_dma.c
  C3M1_Camera/Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_pwr.c
  C3M1_Camera/Core/Src/c3_shutter_timing.c
  compat/runtime.c
  C3M1_Camera/Core/Startup/startup_stm32f103zetx.s
)
objects=()
for file in "${FILES[@]}"; do
  src="$HERE/$file"; obj="$O/$(basename "$file").o"
  echo "compile: ${src##*/}"
  case "$file" in
    C3M1_Camera/Core/Src/c3_camera.c) opts=(-O3);;
    *.s|compat/runtime.c) opts=(-fno-lto);;
    *) opts=();;
  esac
  "$CC" "${CFLAGS[@]}" "${opts[@]}" "${I[@]}" -c "$src" -o "$obj"
  objects+=( "$obj" )
done
"$CC" --target=arm-none-eabi -mcpu=cortex-m3 -mthumb -munaligned-access -nostdlib -fuse-ld=lld \
  -flto=full -Wl,--lto-O2 -Wl,--gc-sections -Wl,-Map="$O/c3m1.map" -Wl,--print-memory-usage \
  -T "$HERE/linker_lld.ld" "${objects[@]}" -o "$O/c3m1.elf"
"$OBJCOPY" -O binary "$O/c3m1.elf" "$O/c3m1.bin"
"$OBJCOPY" -O ihex "$O/c3m1.elf" "$O/c3m1.hex"
ls -lh "$O/c3m1."{elf,bin,hex}
