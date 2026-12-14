# Copyright (c) 2024 Realtek Semiconductor Corp.
# SPDX-License-Identifier: Apache-2.0

zephyr_compile_options(-mcmse)

set(LIB_PATH ${ZEPHYR_CURRENT_MODULE_DIR}/zephyr/blobs/ameba/${CONFIG_SOC_SERIES}/lib)
zephyr_link_libraries_ifdef(CONFIG_MCUBOOT ${LIB_PATH}/lib_bootloader.a)

zephyr_link_libraries_ifdef(CONFIG_WIFI_AMEBA
  ${LIB_PATH}/lib_wifi_whc_ipc_host.a
  ${LIB_PATH}/lib_rtw_event.a
  ${LIB_PATH}/lib_wpa_lite.a
  ${LIB_PATH}/lib_wifi_com_sec.a
  ${LIB_PATH}/lib_coex_api.a
  ${LIB_PATH}/lib_wifi_rtk_app.a
  ${LIB_PATH}/lib_whc_ap.a
)

zephyr_link_libraries_ifdef(CONFIG_REALTEK_AMEBA_ZEPHYR_USB
  ${LIB_PATH}/lib_usbd.a
)

zephyr_link_libraries_ifdef(CONFIG_PM
  ${LIB_PATH}/lib_pmc.a
)
#NOTE: lib_pmc.a depends on lib_chipinfo.a: ChipInfo_MCMInfo， keep link order
zephyr_link_libraries(${LIB_PATH}/lib_chipinfo.a)

zephyr_include_directories(
  include
  source/cmsis
  source/misc
  source/swlib
  source/fwlib/include
  source/usrcfg/include
  source/app/monitor/include
  source/loader/bootloader
  source/loader/mcuboot
)

# used by common
zephyr_library_sources(
  source/fwlib/ram_common/ameba_rtc_io.c
  source/fwlib/ram_common/ameba_reset.c
  source/fwlib/ram_common/ameba_clk.c
  source/fwlib/ram_common/ameba_arch.c
  source/swlib/log.c
  source/fwlib/ram_common/ameba_ipc_api.c
  source/fwlib/ram_common/ameba_ipc_ram.c
  source/fwlib/ram_common/ameba_adc.c
  source/fwlib/ram_common/ameba_loguart.c
)

# used by driver, need use zephyr_library_sources_ifdef
zephyr_library_sources_ifdef(CONFIG_GPIO_AMEBA source/fwlib/ram_common/ameba_gpio.c)
zephyr_library_sources_ifdef(CONFIG_INPUT_CTC_AMEBA source/fwlib/ram_common/ameba_captouch.c)
zephyr_library_sources_ifdef(CONFIG_I2S_AMEBA source/fwlib/ram_common/ameba_audio_clock.c)
zephyr_library_sources_ifdef(CONFIG_I2S_AMEBA source/fwlib/ram_common/ameba_pll.c)
zephyr_library_sources_ifdef(CONFIG_AUDIO_AMEBA_DMIC source/fwlib/ram_common/ameba_codec.c)
zephyr_library_sources_ifdef(CONFIG_SOC_FLASH_AMEBA source/fwlib/ram_common/ameba_flash_ram.c)
zephyr_library_sources_ifdef(CONFIG_DMA_AMEBA source/fwlib/ram_common/ameba_gdma_ram.c)
zephyr_library_sources_ifdef(CONFIG_I2C_AMEBA source/fwlib/ram_common/ameba_i2c.c)
zephyr_library_sources_ifdef(CONFIG_LEDC_AMEBA source/fwlib/ram_common/ameba_ledc.c)
zephyr_library_sources_ifdef(CONFIG_RTC_AMEBA source/fwlib/ram_common/ameba_rtc.c)
zephyr_library_sources_ifdef(CONFIG_SPI_AMEBA source/fwlib/ram_common/ameba_spi.c)
zephyr_library_sources_ifdef(CONFIG_I2S_AMEBA source/fwlib/ram_common/ameba_sport.c)
zephyr_library_sources_ifdef(CONFIG_COUNTER_TMR_AMEBA source/fwlib/ram_common/ameba_tim.c)
if(CONFIG_UART_AMEBA OR CONFIG_REALTEK_AMEBA_ZEPHYR_BT)
    zephyr_library_sources(source/fwlib/ram_common/ameba_uart.c)
endif()
zephyr_library_sources_ifdef(CONFIG_WIFI_AMEBA source/misc/ameba_pmu.c)
zephyr_library_sources_ifdef(CONFIG_PWM_AMEBA source/fwlib/ram_common/ameba_tim.c)

zephyr_library_sources_ifdef(CONFIG_PM
  source/misc/ameba_pmu.c
  source/fwlib/ram_km4/ameba_trustzone.c
  # source/fwlib/ram_common/ameba_pmctimer.c
  # source/fwlib/ram_common/ameba_psram.c
  # source/fwlib/ram_common/ameba_pll.c
  # source/fwlib/ram_common/ameba_pmc_com.c
  # source/fwlib/ram_common/ameba_gpio_ram.c
  # source/fwlib/ram_common/ameba_aontimer.c
  # source/fwlib/ram_km4tz/ameba_pmc.c
)

zephyr_library_sources_ifdef(CONFIG_MCUBOOT
  source/loader/mcuboot/boot_prepare.c
  source/loader/bootloader/bootloader_km4.c
  source/loader/bootloader/boot_ota_km4.c
  source/loader/bootloader/boot_security_km4.c
  source/fwlib/ram_common/ameba_psram.c
  source/fwlib/ram_common/ameba_ldo.c
  source/fwlib/ram_common/ameba_pll.c
  source/fwlib/ram_common/ameba_fault_handle.c
  source/fwlib/ram_km4/ameba_flashclk.c
  source/fwlib/ram_km4/ameba_nor_flash.c
)

if(CONFIG_MCUBOOT)
  zephyr_link_libraries(-T${CMAKE_CURRENT_SOURCE_DIR}/ld/ameba_rom_symbol_acut_s.ld)
else()
zephyr_link_libraries(
    gcc
    -T${CMAKE_CURRENT_SOURCE_DIR}/ld/ameba_rom_symbol_acut.ld
    -T${CMAKE_CURRENT_SOURCE_DIR}/ld/ameba_rom_symbol_stdlib.ld
  )
  ameba_rom_libc_wrap(strcat strncat strchr strncmp strstr)
endif()
